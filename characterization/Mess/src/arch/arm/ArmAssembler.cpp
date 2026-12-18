/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/arm/ArmAssembler.h"
#include "arch/arm/ArmISAUtils.h"
#include <algorithm>

namespace {

std::string scalarDataRegister(int reg) {
    return "x" + std::to_string(arm_isa_utils::scalarDataRegisters[reg % arm_isa_utils::scalarDataRegisters.size()]);
}

std::string emitSafeAdd(const char* reg, int val) {
    std::ostringstream ss;
    if (val < 4096 && val > -4096) {
        ss << "        \"add " << reg << ", " << reg << ", #" << val << ";\\n\"\n";
    } else {
        ss << "        \"movz x9, #0x" << std::hex << (val & 0xFFFF) << ";\\n\"\n";
        if (val > 0xFFFF) ss << "        \"movk x9, #0x" << std::hex << ((val >> 16) & 0xFFFF) << ", LSL #16;\\n\"\n";
        ss << "        \"add " << reg << ", " << reg << ", x9;\\n\"\n";
    }
    return ss.str();
}

AddressingPolicy resolveAddressingPolicy(const KernelConfig& config) {
    if (config.addressing_policy == AddressingPolicy::AUTO) {
        return AddressingPolicy::POST_INCREMENT;
    }
    return config.addressing_policy;
}

std::string emitAddressAdd(const char* base, int offset) {
    std::ostringstream oss;
    if (offset == 0) {
        oss << "        \"mov x8, " << base << ";\\n\"\n";
    } else if (offset > 0 && offset < 4096) {
        oss << "        \"add x8, " << base << ", #" << offset << ";\\n\"\n";
    } else {
        oss << "        \"movz x9, #0x" << std::hex << (offset & 0xFFFF) << ";\\n\"\n";
        if (offset > 0xFFFF) {
            oss << "        \"movk x9, #0x" << std::hex << ((offset >> 16) & 0xFFFF) << ", LSL #16;\\n\"\n";
        }
        oss << "        \"add x8, " << base << ", x9;\\n\"\n";
    }
    return oss.str();
}

int resolvedArmBytesPerMemOp(const KernelConfig& config) {
    if (config.isa_mode == ISAMode::SCALAR) {
        return 8;
    }
    if (config.resolved_bytes_per_mem_op > 0) {
        return config.resolved_bytes_per_mem_op;
    }
    if (arm_isa_utils::isSVEFamilyMode(config.isa_mode)) {
        return 64;
    }
    return arm_isa_utils::isNeonPairMode(config.isa_mode) ? 32 : 16;
}

int resolvedArmBytesPerMemOp(const KernelConfigRand& config, ISAMode mode) {
    if (mode == ISAMode::SCALAR) {
        return 8;
    }
    if (config.resolved_bytes_per_mem_op > 0) {
        return config.resolved_bytes_per_mem_op;
    }
    const int requested_bits = arm_isa_utils::requestedSVEBits(mode);
    if (requested_bits > 0) {
        return requested_bits / 8;
    }
    if (arm_isa_utils::isSVEFamilyMode(mode)) {
        return 64;
    }
    return arm_isa_utils::isNeonPairMode(mode) ? 32 : 16;
}

int resolvedRandomStoreLineBytes(const KernelConfigRand& config) {
    switch (config.store_line_policy) {
        case StoreLinePolicy::CACHELINE_64B:
            return 64;
        case StoreLinePolicy::CACHELINE_NATIVE:
            return (config.resolved_cache_line_bytes > 0) ? config.resolved_cache_line_bytes : 64;
        default:
            return 0;
    }
}

int randomStoreBurstCount(const KernelConfigRand& config, ISAMode mode) {
    const int bytes_per_store = resolvedArmBytesPerMemOp(config, mode);
    const int line_bytes = resolvedRandomStoreLineBytes(config);
    if (line_bytes <= 0 || bytes_per_store <= 0 || bytes_per_store >= line_bytes) {
        return 1;
    }
    return std::max(1, line_bytes / bytes_per_store);
}

uint64_t randomStoreLineMask(const KernelConfigRand& config, ISAMode mode) {
    const int bytes_per_store = resolvedArmBytesPerMemOp(config, mode);
    const int burst_count = randomStoreBurstCount(config, mode);
    const uint64_t line_elements = static_cast<uint64_t>(std::max(1, (bytes_per_store * burst_count) / 8));
    if (line_elements <= 1) {
        return 0xFFFFFFFFFFFFFFFFULL;
    }
    return ~(line_elements - 1ULL);
}

AddressingPolicy resolveRandomAddressingPolicy(const KernelConfigRand& config) {
    if (config.addressing_policy == AddressingPolicy::AUTO) {
        return AddressingPolicy::POST_INCREMENT;
    }
    return config.addressing_policy;
}

int nextArmLabelId() {
    static int next_id = 0;
    return ++next_id;
}

std::string emitSveSequentialDynamicStoreBurst(int reg, const char* op) {
    std::ostringstream oss;
    const int label_id = nextArmLabelId();
    const std::string done = ".L_mess_sve_seq_store_done_" + std::to_string(label_id);
    oss << "        \"" << op << " {z" << reg << ".d}, p0, [x20];\\n\"\n"
        << "        \"addvl x20, x20, #1;\\n\"\n";
    for (int burst = 1; burst < 8; ++burst) {
        oss << "        \"cmp x26, #" << burst << ";\\n\"\n"
            << "        \"b.le " << done << ";\\n\"\n"
            << "        \"" << op << " {z" << reg << ".d}, p0, [x20];\\n\"\n"
            << "        \"addvl x20, x20, #1;\\n\"\n";
    }
    oss << "        \"" << done << ":\\n\"\n";
    return oss.str();
}

std::string emitSveRandomDynamicStoreBurst(int reg, const char* op, const char* base_reg) {
    std::ostringstream oss;
    const int label_id = nextArmLabelId();
    const std::string done = ".L_mess_sve_rand_store_done_" + std::to_string(label_id);
    oss << "        \"" << op << " {z" << reg << ".d}, p0, [" << base_reg << "];\\n\"\n";
    for (int burst = 1; burst < 8; ++burst) {
        oss << "        \"cmp x26, #" << burst << ";\\n\"\n"
            << "        \"b.le " << done << ";\\n\"\n"
            << "        \"addvl x8, x8, #1;\\n\"\n"
            << "        \"" << op << " {z" << reg << ".d}, p0, [x8];\\n\"\n";
    }
    oss << "        \"" << done << ":\\n\"\n";
    return oss.str();
}

std::string emitArmRandomStoreValueSeed(ISAMode mode, int reg) {
    std::ostringstream oss;
    if (mode == ISAMode::SCALAR) {
        oss << "        \"mov " << scalarDataRegister(reg) << ", x6;\\n\"\n";
        return oss.str();
    }
    if (arm_isa_utils::isSVEFamilyMode(mode)) {
        // Random write traffic should carry changing data, not a permanently zeroed z-reg.
        oss << "        \"dup z" << reg << ".d, x6;\\n\"\n";
        return oss.str();
    }

    if (arm_isa_utils::isNeonPairMode(mode)) {
        const int qreg = (reg * 2) % 32;
        oss << "        \"dup v" << qreg << ".2d, x6;\\n\"\n"
            << "        \"dup v" << (qreg + 1) << ".2d, x13;\\n\"\n";
        return oss.str();
    }

    oss << "        \"dup v" << (reg % 32) << ".2d, x6;\\n\"\n";
    return oss.str();
}

std::string emitArmVlConfigurationHelpers() {
    return R"ARM(#include <stdlib.h>
#include <stdio.h>
#if defined(__GNUC__)
#define MESS_MAYBE_UNUSED __attribute__((unused))
#else
#define MESS_MAYBE_UNUSED
#endif
#if defined(__linux__) && defined(__aarch64__)
#include <sys/prctl.h>
#include <linux/prctl.h>
#include <asm/sigcontext.h>
#if defined(__ARM_FEATURE_SVE)
#include <arm_sve.h>
#endif
static MESS_MAYBE_UNUSED int mess_arm_instruction_sve_vl_bytes(void)
{
#if defined(__ARM_FEATURE_SVE)
    return (int)svcntb();
#else
    return -1;
#endif
}
static MESS_MAYBE_UNUSED int mess_arm_current_sve_vl_bytes(void)
{
#if defined(PR_SVE_GET_VL) && defined(PR_SVE_VL_LEN_MASK)
    long current = prctl(PR_SVE_GET_VL);
    if (current < 0) {
        perror("prctl(PR_SVE_GET_VL)");
        abort();
    }
    int active_bytes = (int)(current & PR_SVE_VL_LEN_MASK);
    int instruction_bytes = mess_arm_instruction_sve_vl_bytes();
    if (instruction_bytes > 0 && instruction_bytes != active_bytes) {
        fprintf(stderr,
                "SVE VL validation mismatch: PR_SVE_GET_VL reports %d bits but instructions report %d bits\n",
                active_bytes * 8, instruction_bytes * 8);
        abort();
    }
    return active_bytes;
#else
    return 0;
#endif
}
static MESS_MAYBE_UNUSED int mess_arm_configure_sve_vl_bytes(int requested_bits, int require_exact)
{
#if defined(PR_SVE_SET_VL) && defined(PR_SVE_VL_LEN_MASK) && (defined(PR_SVE_VL_MAX) || defined(SVE_VL_MAX))
#if defined(PR_SVE_VL_MAX)
    const unsigned long mess_sve_max_vl = (unsigned long)PR_SVE_VL_MAX;
#else
    const unsigned long mess_sve_max_vl = (unsigned long)SVE_VL_MAX;
#endif
    unsigned long requested = (requested_bits > 0) ? (unsigned long)(requested_bits / 8) : mess_sve_max_vl;
    long configured = prctl(PR_SVE_SET_VL, requested);
    if (configured < 0) {
        perror("prctl(PR_SVE_SET_VL)");
        abort();
    }
    long current = prctl(PR_SVE_GET_VL);
    if (current < 0) {
        perror("prctl(PR_SVE_GET_VL)");
        abort();
    }
    int active_bytes = (int)(current & PR_SVE_VL_LEN_MASK);
    if (active_bytes <= 0) {
        active_bytes = (int)(configured & PR_SVE_VL_LEN_MASK);
    }
    if (active_bytes <= 0) {
        fprintf(stderr, "Failed to resolve active SVE VL after PR_SVE_SET_VL\n");
        abort();
    }
    int instruction_bytes = mess_arm_instruction_sve_vl_bytes();
    if (instruction_bytes > 0 && instruction_bytes != active_bytes) {
        fprintf(stderr,
                "SVE VL validation mismatch after PR_SVE_SET_VL: PR_SVE_GET_VL reports %d bits but instructions report %d bits\n",
                active_bytes * 8, instruction_bytes * 8);
        abort();
    }
    if (require_exact && requested_bits > 0 && active_bytes != (requested_bits / 8)) {
        fprintf(stderr, "Requested SVE VL %d bits but kernel configured %d bits\n",
                requested_bits, active_bytes * 8);
        abort();
    }
    return active_bytes;
#else
    (void)requested_bits;
    (void)require_exact;
    return 0;
#endif
}
#else
static MESS_MAYBE_UNUSED int mess_arm_instruction_sve_vl_bytes(void)
{
    return -1;
}
static MESS_MAYBE_UNUSED int mess_arm_current_sve_vl_bytes(void)
{
    return 0;
}
static MESS_MAYBE_UNUSED int mess_arm_configure_sve_vl_bytes(int requested_bits, int require_exact)
{
    (void)requested_bits;
    (void)require_exact;
    return 0;
}
#endif

static MESS_MAYBE_UNUSED int mess_arm_store_burst_count(int bytes_per_op, int target_line_bytes)
{
    if (target_line_bytes <= 0 || bytes_per_op <= 0 || bytes_per_op >= target_line_bytes) {
        return 1;
    }
    return target_line_bytes / bytes_per_op;
}

)ARM";
}

std::string emitMovImmediate(const char* reg, int value) {
    std::ostringstream oss;
    oss << "        \"movz " << reg << ", #0x" << std::hex << (value & 0xFFFF) << ";\\n\"\n";
    if (value > 0xFFFF) {
        oss << "        \"movk " << reg << ", #0x" << std::hex << ((value >> 16) & 0xFFFF) << ", LSL #16;\\n\"\n";
    }
    return oss.str();
}

std::string emitSveIndexedAddress(const char* base, int op_index) {
    std::ostringstream oss;
    if (op_index == 0) {
        oss << "        \"mov x15, x21;\\n\"\n";
    } else {
        oss << emitMovImmediate("x9", op_index);
        oss << "        \"madd x15, x9, x28, x21;\\n\"\n";
    }
    oss << "        \"lsl x15, x15, #3;\\n\"\n"
        << "        \"add x8, " << base << ", x15;\\n\"\n";
    return oss.str();
}

std::string emitSveSequentialDynamicStoreBurstIndexed(int reg, const char* op, int op_index) {
    std::ostringstream oss;
    const int label_id = nextArmLabelId();
    const std::string done = ".L_mess_sve_seq_store_idx_done_" + std::to_string(label_id);
    oss << emitSveIndexedAddress("x20", op_index);
    oss << "        \"" << op << " {z" << reg << ".d}, p0, [x8];\\n\"\n";
    for (int burst = 1; burst < 8; ++burst) {
        oss << "        \"cmp x26, #" << burst << ";\\n\"\n"
            << "        \"b.le " << done << ";\\n\"\n"
            << "        \"add x8, x8, x28, lsl #3;\\n\"\n"
            << "        \"" << op << " {z" << reg << ".d}, p0, [x8];\\n\"\n";
    }
    oss << "        \"" << done << ":\\n\"\n";
    return oss.str();
}

int maxArmDataRegistersForMode(ISAMode mode) {
    if (mode == ISAMode::SCALAR) {
        return arm_isa_utils::scalarDataRegisters.size();
    }
    return arm_isa_utils::isNeonPairMode(mode) ? 16 : 32;
}

int usedArmDataRegisters(const KernelConfig& config) {
    if (config.single_registers) {
        return 1;
    }
    return std::max(1, std::min(config.num_simd_registers, maxArmDataRegistersForMode(config.isa_mode)));
}

int usedArmDataRegisters(const KernelConfigRand& config, ISAMode mode) {
    if (config.single_registers) {
        return 1;
    }
    return std::max(1, std::min(config.num_simd_registers, maxArmDataRegistersForMode(mode)));
}

std::string armSequentialDataClobbers(const KernelConfig& config) {
    std::ostringstream oss;
    const int used_regs = usedArmDataRegisters(config);
    if (config.isa_mode == ISAMode::SCALAR) {
        for (int reg = 0; reg < used_regs; ++reg) {
            oss << ", \"" << scalarDataRegister(reg) << "\"";
        }
        return oss.str();
    }
    if (arm_isa_utils::isSVEFamilyMode(config.isa_mode)) {
        for (int reg = 0; reg < used_regs; ++reg) {
            oss << ", \"z" << reg << "\"";
        }
        oss << ", \"p0\"";
        return oss.str();
    }

    const char* vreg = config.apple_silicon ? "v" : "q";
    for (int reg = 0; reg < used_regs; ++reg) {
        if (arm_isa_utils::isNeonPairMode(config.isa_mode)) {
            const int qreg = (reg * 2) % 32;
            oss << ", \"" << vreg << qreg << "\", \"" << vreg << (qreg + 1) << "\"";
        } else {
            oss << ", \"" << vreg << reg << "\"";
        }
    }
    return oss.str();
}

}

std::string ArmAssembler::generateLoad(int offset, int reg) const {
    std::ostringstream oss;
    AddressingPolicy policy = resolveAddressingPolicy(config_);

    if (config_.isa_mode == ISAMode::SCALAR) {
        if (policy == AddressingPolicy::POST_INCREMENT) {
            oss << "        \"ldr " << scalarDataRegister(reg) << ", [x19], #8;\\n\"\n";
        } else {
            oss << "        \"lsl x15, x21, #3;\\n\"\n"
                << emitAddressAdd("x19", offset)
                << "        \"add x8, x8, x15;\\n\"\n"
                << "        \"ldr " << scalarDataRegister(reg) << ", [x8];\\n\"\n";
        }
        return oss.str();
    }

    if (arm_isa_utils::isSVEFamilyMode(config_.isa_mode)) {
        if (policy == AddressingPolicy::POST_INCREMENT) {
            oss << "        \"ld1d {z" << reg << ".d}, p0/z, [x19];\\n\"\n"
                << "        \"addvl x19, x19, #1;\\n\"\n";
        } else {
            const int op_index = offset / std::max(1, resolvedArmBytesPerMemOp(config_));
            oss << emitSveIndexedAddress("x19", op_index)
                << "        \"ld1d {z" << reg << ".d}, p0/z, [x8];\\n\"\n";
        }
    } else {
        const bool pair_mode = arm_isa_utils::isNeonPairMode(config_.isa_mode);
        int qreg = pair_mode ? ((reg * 2) % 32) : (reg % 32);
        if (policy == AddressingPolicy::POST_INCREMENT) {
            int step = resolvedArmBytesPerMemOp(config_);
            if (pair_mode) {
                oss << "        \"ldp q" << qreg << ", q" << (qreg + 1) << ", [x19], #" << step << ";\\n\"\n";
            } else {
                oss << "        \"ldr q" << qreg << ", [x19], #" << step << ";\\n\"\n";
            }
        } else {
            oss << "        \"lsl x15, x21, #3;\\n\"\n";
            oss << emitAddressAdd("x19", offset);
            oss << "        \"add x8, x8, x15;\\n\"\n";
            if (pair_mode) {
                oss << "        \"ldp q" << qreg << ", q" << (qreg + 1) << ", [x8];\\n\"\n";
            } else {
                oss << "        \"ldr q" << qreg << ", [x8];\\n\"\n";
            }
        }
    }
    return oss.str();
}

std::string ArmAssembler::generateStore(int offset, int reg) const {
    std::ostringstream oss;
    AddressingPolicy policy = resolveAddressingPolicy(config_);

    if (config_.isa_mode == ISAMode::SCALAR) {
        if (policy == AddressingPolicy::POST_INCREMENT) {
            oss << "        \"str " << scalarDataRegister(reg) << ", [x20], #8;\\n\"\n";
        } else {
            oss << "        \"lsl x15, x21, #3;\\n\"\n"
                << emitAddressAdd("x20", offset)
                << "        \"add x8, x8, x15;\\n\"\n"
                << "        \"str " << scalarDataRegister(reg) << ", [x8];\\n\"\n";
        }
        return oss.str();
    }

    if (arm_isa_utils::isSVEFamilyMode(config_.isa_mode)) {
        std::string op = config_.use_nontemporal_stores ? "stnt1d" : "st1d";
        if (policy == AddressingPolicy::POST_INCREMENT) {
            oss << emitSveSequentialDynamicStoreBurst(reg, op.c_str());
        } else {
            const int op_index = offset / std::max(1, resolvedArmBytesPerMemOp(config_));
            oss << emitSveSequentialDynamicStoreBurstIndexed(reg, op.c_str(), op_index);
        }
    } else {
        const bool pair_mode = arm_isa_utils::isNeonPairMode(config_.isa_mode);
        int qreg = pair_mode ? ((reg * 2) % 32) : (reg % 32);
        if (policy == AddressingPolicy::POST_INCREMENT) {
            int step = resolvedArmBytesPerMemOp(config_);
            if (pair_mode) {
                oss << "        \"stp q" << qreg << ", q" << (qreg + 1) << ", [x20], #" << step << ";\\n\"\n";
            } else {
                oss << "        \"str q" << qreg << ", [x20], #" << step << ";\\n\"\n";
            }
        } else {
            oss << "        \"lsl x15, x21, #3;\\n\"\n";
            oss << emitAddressAdd("x20", offset);
            oss << "        \"add x8, x8, x15;\\n\"\n";
            if (pair_mode) {
                oss << "        \"stp q" << qreg << ", q" << (qreg + 1) << ", [x8];\\n\"\n";
            } else {
                oss << "        \"str q" << qreg << ", [x8];\\n\"\n";
            }
        }
    }
    return oss.str();
}

std::string ArmAssembler::generateLoopControl(int increment, int labelId) const {
    std::ostringstream oss;

    oss << "\n";
    if (arm_isa_utils::isSVEFamilyMode(config_.isa_mode)) {
        oss << "        \"add x21, x21, x27;\\n\"\n";
    } else {
        // Kernel generator passes increments in bytes. The outer loop counter x21 tracks elements.
        int loopIncrement = increment / 8;
        oss << emitSafeAdd("x21", loopIncrement);
    }

    oss << "        \"cmp x21, x22;\\n\"\n";
    oss << "        \"blt "
        << (config_.isa_mode == ISAMode::SCALAR ? "3b" : "..L_" + std::to_string(labelId)) << ";\\n\"\n";
    return oss.str();
}

std::string ArmAssembler::generatePause() const {
    // Avoid call overhead when pause is zero; execute the delay inline only when needed.
    return "        \"cbz x4, 2f;\\n\"\n"
           "        \"mov x10, x4;\\n\"\n"
           "        \"1:\\n\"\n"
           "        \"nop;\\n\"\n"
           "        \"subs x10, x10, #1;\\n\"\n"
           "        \"b.ne 1b;\\n\"\n"
           "        \"2:\\n\"\n";
}

std::string ArmAssembler::generateHeader() const {
    std::ostringstream oss;
    oss << "/*\n"
        << " * Generated by Mess Kernel Generator (ARM)\n"
        << " * Mode: MultiSequential access\n"
        << " */\n\n"
        << "#include <stdio.h>\n"
        << "#include <unistd.h>\n"
        << emitArmVlConfigurationHelpers()
        << "#include \"utils.h\"\n\n"
        << "void print_usage(char *argv[], char* usage)\n"
        << "{\n"
        << "    fprintf(stderr,\"Usage: %s %s\", argv[0], usage);\n"
        << "}\n\n";
    return oss.str();
}

std::string ArmAssembler::generateRegisterSetup() const {
    std::ostringstream oss;
    if (arm_isa_utils::isSVEFamilyMode(config_.isa_mode)) {
        oss << "    int mess_sve_bytes_per_op = 0;\n";
        oss << "    int mess_sve_store_burst_count = 1;\n";
        oss << "    ssize_t mess_sve_loop_increment_elements = 0;\n";
        oss << "    ssize_t mess_sve_elements_per_op = 0;\n";
        const int requested_bits = arm_isa_utils::requestedSVEBits(config_.isa_mode);
        if (config_.isa_mode == ISAMode::SVE) {
            oss << "    mess_sve_bytes_per_op = mess_arm_current_sve_vl_bytes();\n";
        } else if (config_.isa_mode == ISAMode::SVE_MAX || requested_bits > 0) {
            const int require_exact = requested_bits > 0 ? 1 : 0;
            oss << "    mess_sve_bytes_per_op = mess_arm_configure_sve_vl_bytes("
                << requested_bits << ", " << require_exact << ");\n"
                << "    (void)mess_sve_bytes_per_op;\n";
        }
        oss << "    mess_sve_elements_per_op = (ssize_t)(mess_sve_bytes_per_op / 8);\n";
    }
    oss << "\n";
    return oss.str();
}

std::string ArmAssembler::generateVectorRegisterInit() const {
    if (config_.isa_mode == ISAMode::SCALAR) {
        std::ostringstream oss;
        for (int reg = 0; reg < usedArmDataRegisters(config_); ++reg) {
            oss << "      \"mov " << scalarDataRegister(reg) << ", #1;\\n\"\n";
        }
        return oss.str();
    }
    if (arm_isa_utils::isSVEFamilyMode(config_.isa_mode)) {
        return "      \"ptrue p0.d;\\n\"\n";
    }
    return "";
}

std::string ArmAssembler::generateFooter() const {
    return "";
}

std::string ArmAssembler::generateAsmStart() const {
    if (arm_isa_utils::isSVEFamilyMode(config_.isa_mode)) {
        return "    asm __volatile__ (\n"
               "      \"mov x21, #0x0;\\n\"\n"
               "      \"mov x19, %0;\\n\"\n"
               "      \"mov x20, %3;\\n\"\n"
               "      \"mov x22, %1;\\n\"\n"
               "      \"mov x4, %2;\\n\"\n"
               "      \"mov x26, %4;\\n\"\n"
               "      \"mov x27, %5;\\n\"\n"
               "      \"mov x28, %6;\\n\"";
    }
    return "    asm __volatile__ (\n"
           "      \"mov x21, #0x0;\\n\"\n"
           "      \"mov x19, %0;\\n\"\n"
           "      \"mov x20, %3;\\n\"\n"
           "      \"mov x22, %1;\\n\"\n"
           "      \"mov x4, %2;\\n\"";
}

std::string ArmAssembler::generateAsmEnd() const {
    std::ostringstream oss;
    if (arm_isa_utils::isSVEFamilyMode(config_.isa_mode)) {
        oss << "      :\n"
            << "      : \"r\" (a_array), \"r\" (*array_size), \"r\" (*pause), \"r\" (b_array), \"r\" (mess_sve_store_burst_count), \"r\" (mess_sve_loop_increment_elements), \"r\" (mess_sve_elements_per_op)\n"
            << "      : \"x4\", \"x8\", \"x9\", \"x10\", \"x15\", \"x19\", \"x20\", \"x21\", \"x22\", \"x26\", \"x27\", \"x28\""
            << armSequentialDataClobbers(config_)
            << ", \"memory\", \"cc\"\n"
            << "    );\n";
    } else {
        oss << "      :\n"
            << "      : \"r\" (a_array), \"r\" (*array_size), \"r\" ("
            << (config_.isa_mode == ISAMode::SCALAR ? "(ssize_t)*pause" : "*pause")
            << "), \"r\" (b_array)\n"
            << "      : \"x4\", \"x8\", \"x9\", \"x10\", \"x15\", \"x19\", \"x20\", \"x21\", \"x22\""
            << armSequentialDataClobbers(config_)
            << ", \"memory\", \"cc\"\n"
            << "    );\n";
    }
    return oss.str();
}

std::string ArmAssembler::getPointerChaseInstruction() const {
    return "        \"adds x3, %2, %1;\\n ldr %1, [x3];\\n\"";
}

std::string ArmAssembler::generatePointerChaseBurstLoop() const {
    return R"(
        register uint64_t i asm("x0") = BURST_ITERS;
        register struct line *start asm("x1") = array;
        register uint64_t next asm("x2") = current_offset;

        __asm__ __volatile__ (
            "start_loop_%=:\n"
            #include "loop.h"
            "subs %0, %0, #1;\n"
            "bne start_loop_%=;\n"
            : "+r" (i), "+r" (next)
            : "r" (start)
            : "x3", "cc", "memory"
        );

        current_offset = next;
)";
}

std::string ArmAssembler::generateNopFile() const {
    return R"(#include <stdlib.h>
#include <stdio.h>


void volatile nop_(void) {

    asm __volatile__ (
      "cmp x4, #0x0;\n"
      "bne 1f;\n"
      "b 3f;\n"
      "1:\n"
      "mov x10, x4;\n"
      "2:\n"
      "nop;\n"
      "subs x10, x10, #0x01;\n"
      "cmp x10, #0x0;\n"
      "bne 2b;\n"
      "3:\n"
      :
      :
      : "x30", "x4", "x10"
    );

}
)";
}

// Random access methods
std::string ArmAssembler::generateRandomHeader(const KernelConfigRand& /*config*/) const {
    std::ostringstream oss;
    oss << "/*\n"
        << " * Generated by Mess Kernel Generator (ARM)\n"
        << " * Mode: Random access with LCG\n"
        << " */\n\n"
        << "#include <stdio.h>\n"
        << "#include <unistd.h>\n"
        << emitArmVlConfigurationHelpers()
        << "#include \"utils.h\"\n\n"
        << "void print_usage(char *argv[], char* usage)\n"
        << "{\n"
        << "    fprintf(stderr,\"Usage: %s %s\", argv[0], usage);\n"
        << "}\n\n";
    return oss.str();
}

std::string ArmAssembler::generateRandomRegisterSetup() const {
    std::ostringstream oss;
    oss << "    double *a = a_array;\n"
        << "    double *b = b_array;\n\n"
        << "    ssize_t i = 0;\n"
        << "    ssize_t n = *array_size;\n"
        << "    int *p = pause;\n"
        << "    int s = shift_amount;\n";
    if (arm_isa_utils::isSVEFamilyMode(config_.isa_mode)) {
        oss << "    int mess_sve_bytes_per_op = 0;\n";
        oss << "    int mess_sve_store_burst_count = 1;\n"
            << "    ssize_t mess_sve_loop_increment_elements = 0;\n"
            << "    ssize_t mess_sve_elements_per_op = 0;\n";
    }
    oss << "\n";
    return oss.str();
}

std::string ArmAssembler::generateRandomConstantInitialization(const KernelConfigRand& config) const {
    std::ostringstream oss;
    ISAMode mode = (config.isa_mode == ISAMode::AUTO) ? config_.isa_mode : config.isa_mode;
    int max_regs = usedArmDataRegisters(config, mode);
    
    auto load_const = [](const char* reg, uint64_t val) {
        std::ostringstream ss;
        ss << "        \"movz " << reg << ", #0x" << std::hex << (val & 0xFFFF) << ", LSL #0;\\n\"\n";
        if ((val >> 16) & 0xFFFF) ss << "        \"movk " << reg << ", #0x" << std::hex << ((val >> 16) & 0xFFFF) << ", LSL #16;\\n\"\n";
        if ((val >> 32) & 0xFFFF) ss << "        \"movk " << reg << ", #0x" << std::hex << ((val >> 32) & 0xFFFF) << ", LSL #32;\\n\"\n";
        if ((val >> 48) & 0xFFFF) ss << "        \"movk " << reg << ", #0x" << std::hex << ((val >> 48) & 0xFFFF) << ", LSL #48;\\n\"\n";
        return ss.str();
    };
    
    oss << "        \"mov x20, %0;\\n\"\n"
        << "        \"mov x21, %1;\\n\"\n"
        << "        \"mov x22, %2;\\n\"\n"
        << "        \"mov x23, %3;\\n\"\n"
        << "        \"mov x24, %4;\\n\"\n"
        << "        \"mov x25, %5;\\n\"\n";
    if (arm_isa_utils::isSVEFamilyMode(mode)) {
        oss << "        \"mov x26, %6;\\n\"\n"
            << "        \"mov x27, %7;\\n\"\n"
            << "        \"mov x28, %8;\\n\"\n";
    }

    oss << load_const("x2", config.lcg_multiplier);
    oss << load_const("x9", config.lcg_addend);
    oss << load_const("x14", config.bit_mask_63);
    
    if (arm_isa_utils::isSVEFamilyMode(mode)) {
        oss << "        \"mul x5, x26, x28;\\n\"\n"
            << "        \"sub x5, x5, #1;\\n\"\n"
            << "        \"mvn x5, x5;\\n\"\n"
            << "        \"ptrue p0.d;\\n\"\n";
        for (int reg = 0; reg < max_regs; ++reg) {
            oss << "        \"eor z" << reg << ".d, z" << reg << ".d, z" << reg << ".d;\\n\"\n";
        }
    } else {
        oss << load_const("x5", randomStoreLineMask(config, mode));
        for (int reg = 0; reg < max_regs; ++reg) {
            if (mode == ISAMode::SCALAR) {
                oss << "        \"mov " << scalarDataRegister(reg) << ", #1;\\n\"\n";
            } else if (arm_isa_utils::isNeonPairMode(mode)) {
                const int qreg = (reg * 2) % 32;
                oss << "        \"eor v" << qreg << ".16b, v" << qreg << ".16b, v" << qreg << ".16b;\\n\"\n";
                oss << "        \"eor v" << (qreg + 1) << ".16b, v" << (qreg + 1) << ".16b, v" << (qreg + 1) << ".16b;\\n\"\n";
            } else {
                oss << "        \"eor v" << reg << ".16b, v" << reg << ".16b, v" << reg << ".16b;\\n\"\n";
            }
        }
    }
    oss << "        \"mov x6, #1;\\n\"\n"; 
    
    return oss.str();
}

std::string ArmAssembler::generateRandomLCGBlock(bool is_read, int reg, const KernelConfigRand& config) const {
    std::ostringstream oss;
    ISAMode mode = (config.isa_mode == ISAMode::AUTO) ? config_.isa_mode : config.isa_mode;
    const int bytes_per_op = resolvedArmBytesPerMemOp(config, mode);
    const int burst_count = is_read ? 1 : randomStoreBurstCount(config, mode);
    const AddressingPolicy policy = resolveRandomAddressingPolicy(config);
    const char* sve_store_op = config.use_nontemporal_stores ? "stnt1d" : "st1d";
    
    oss << "        \"mul x6, x6, x2;\\n\"\n"      
        << "        \"add x6, x6, x9;\\n\"\n"      
        << "        \"and x6, x6, x14;\\n\"\n"     
        << "        \"lsr x13, x6, x25;\\n\"\n";

    if (!is_read && burst_count > 1) {
        oss << "        \"and x13, x13, x5;\\n\"\n";
    }

    oss << "        \"lsl x8, x13, #3;\\n\"\n";

    if (is_read) {
        oss << "        \"add x8, x8, x21;\\n\"\n";
    } else {
        oss << "        \"add x8, x8, x20;\\n\"\n";
    }

    for (int burst = 0; burst < burst_count; ++burst) {
        const int byte_offset = burst * bytes_per_op;

        if (policy == AddressingPolicy::INDEXED && byte_offset > 0) {
            oss << "        \"add x11, x8, #" << byte_offset << ";\\n\"\n";
        }

        const char* base_reg = (policy == AddressingPolicy::INDEXED && byte_offset > 0) ? "x11" : "x8";
        if (mode == ISAMode::SCALAR) {
            if (!is_read) {
                oss << emitArmRandomStoreValueSeed(mode, reg);
            }
            oss << "        \"" << (is_read ? "ldr " : "str ") << scalarDataRegister(reg)
                << ", [" << base_reg << "]";
            if (policy == AddressingPolicy::POST_INCREMENT) {
                oss << ", #8";
            }
            oss << ";\\n\"\n";
            continue;
        }
        if (is_read) {
            if (arm_isa_utils::isSVEFamilyMode(mode)) {
                oss << "        \"ld1d {z" << reg << ".d}, p0/z, [" << base_reg << "];\\n\"\n";
            } else {
                const bool pair_mode = arm_isa_utils::isNeonPairMode(mode);
                int qreg = pair_mode ? ((reg * 2) % 32) : (reg % 32);
                if (policy == AddressingPolicy::POST_INCREMENT) {
                    if (pair_mode) {
                        oss << "        \"ldp q" << qreg << ", q" << (qreg + 1) << ", [" << base_reg << "], #" << bytes_per_op << ";\\n\"\n";
                    } else {
                        oss << "        \"ldr q" << qreg << ", [" << base_reg << "], #" << bytes_per_op << ";\\n\"\n";
                    }
                } else {
                    if (pair_mode) {
                        oss << "        \"ldp q" << qreg << ", q" << (qreg + 1) << ", [" << base_reg << "];\\n\"\n";
                    } else {
                        oss << "        \"ldr q" << qreg << ", [" << base_reg << "];\\n\"\n";
                    }
                }
            }
        } else {
            oss << emitArmRandomStoreValueSeed(mode, reg);
            if (arm_isa_utils::isSVEFamilyMode(mode)) {
                if (policy == AddressingPolicy::POST_INCREMENT) {
                    if (burst == 0) {
                        oss << emitSveRandomDynamicStoreBurst(reg, sve_store_op, base_reg);
                    }
                } else if (burst == 0) {
                    oss << "        \"" << sve_store_op << " {z" << reg << ".d}, p0, [" << base_reg << "];\\n\"\n";
                    const int label_id = nextArmLabelId();
                    const std::string done = ".L_mess_sve_rand_idx_store_done_" + std::to_string(label_id);
                    for (int extra = 1; extra < 8; ++extra) {
                        oss << "        \"cmp x26, #" << extra << ";\\n\"\n"
                            << "        \"b.le " << done << ";\\n\"\n"
                            << "        \"add x8, x8, x28, lsl #3;\\n\"\n"
                            << "        \"" << sve_store_op << " {z" << reg << ".d}, p0, [x8];\\n\"\n";
                    }
                    oss << "        \"" << done << ":\\n\"\n";
                }
            } else {
                const bool pair_mode = arm_isa_utils::isNeonPairMode(mode);
                int qreg = pair_mode ? ((reg * 2) % 32) : (reg % 32);
                if (policy == AddressingPolicy::POST_INCREMENT) {
                    if (pair_mode) {
                        oss << "        \"stp q" << qreg << ", q" << (qreg + 1) << ", [" << base_reg << "], #" << bytes_per_op << ";\\n\"\n";
                    } else {
                        oss << "        \"str q" << qreg << ", [" << base_reg << "], #" << bytes_per_op << ";\\n\"\n";
                    }
                } else {
                    if (pair_mode) {
                        oss << "        \"stp q" << qreg << ", q" << (qreg + 1) << ", [" << base_reg << "];\\n\"\n";
                    } else {
                        oss << "        \"str q" << qreg << ", [" << base_reg << "];\\n\"\n";
                    }
                }
            }
        }
    }
    
    return oss.str();
}

std::string ArmAssembler::generateRandomPause() const {
     return "        \"ldr w4, [x24];\\n\"\n"
            "        \"cbz x4, 2f;\\n\"\n"
            "        \"mov x10, x4;\\n\"\n"
            "        \"1:\\n\"\n"
            "        \"nop;\\n\"\n"
            "        \"subs x10, x10, #1;\\n\"\n"
            "        \"b.ne 1b;\\n\"\n"
            "        \"2:\\n\"\n";
}

std::string ArmAssembler::generateRandomLoopControl(int increment, int ratio) const {
    std::ostringstream oss;

    oss << "\n        \"//-----------------------------------------------\\n\"\n"
        << "\n";
    if (arm_isa_utils::isSVEFamilyMode(config_.isa_mode)) {
        oss << "        \"add x22, x22, x27;\\n\"\n";
    } else {
        oss << emitSafeAdd("x22", increment);
    }
    oss << "        \"cmp x22, x23;\\n\"\n"
        << "        \"b.lo "
        << (config_.isa_mode == ISAMode::SCALAR ? "3b" : "..L_" + std::to_string(ratio)) << ";\\n\"\n";
    return oss.str();
}

std::string ArmAssembler::generateRandomClobbers(const KernelConfigRand& config) const {
    std::ostringstream oss;
    ISAMode mode = (config.isa_mode == ISAMode::AUTO) ? config_.isa_mode : config.isa_mode;
    int max_regs = usedArmDataRegisters(config, mode);

    oss << "        \"x2\", \"x4\", \"x5\", \"x6\", \"x8\", \"x9\", \"x10\", \"x11\", \"x13\", \"x14\", \"x20\", \"x21\", \"x22\", \"x23\", \"x24\", \"x25\"";
    if (mode == ISAMode::SCALAR) {
        for (int reg = 0; reg < max_regs; ++reg) {
            oss << ", \"" << scalarDataRegister(reg) << "\"";
        }
        return oss.str();
    }
    if (arm_isa_utils::isSVEFamilyMode(mode)) {
        oss << ", \"x26\", \"x27\", \"x28\"";
        for (int reg = 0; reg < max_regs; ++reg) {
            oss << ", \"z" << reg << "\"";
        }
        oss << ", \"p0\"";
        return oss.str();
    }

    const char* vreg = config_.apple_silicon ? "v" : "q";
    for (int reg = 0; reg < max_regs; ++reg) {
        if (arm_isa_utils::isNeonPairMode(mode)) {
            const int qreg = (reg * 2) % 32;
            oss << ", \"" << vreg << qreg << "\", \"" << vreg << (qreg + 1) << "\"";
        } else {
            oss << ", \"" << vreg << reg << "\"";
        }
    }
    return oss.str();
}

std::string ArmAssembler::generateRandomAsmEnd(const KernelConfigRand& config) const {
    ISAMode mode = (config.isa_mode == ISAMode::AUTO) ? config_.isa_mode : config.isa_mode;
    if (arm_isa_utils::isSVEFamilyMode(mode)) {
        return "      :\n"
               "      : \"r\" (a), \"r\" (b), \"r\" (i), \"r\" (n), \"r\" (p), \"r\" (s), \"r\" (mess_sve_store_burst_count), \"r\" (mess_sve_loop_increment_elements), \"r\" (mess_sve_elements_per_op)\n"
               "      : " + generateRandomClobbers(config) + ", \"memory\", \"cc\"\n"
               "    );\n";
    }
    return "      :\n"
           "      : \"r\" (a), \"r\" (b), \"r\" (i), \"r\" (n), \"r\" (p), \"r\" (" +
           std::string(mode == ISAMode::SCALAR ? "(ssize_t)s" : "s") + ")\n"
           "      : " + generateRandomClobbers(config) + ", \"memory\", \"cc\"\n"
           "    );\n";
}

