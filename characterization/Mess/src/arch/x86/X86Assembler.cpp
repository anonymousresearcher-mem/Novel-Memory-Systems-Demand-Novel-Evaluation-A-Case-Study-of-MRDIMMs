/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/x86/X86Assembler.h"
#include <algorithm>

namespace {

AddressingPolicy resolveAddressingPolicy(const KernelConfig& config) {
    if (config.addressing_policy == AddressingPolicy::AUTO) {
        // x86 has no post-increment memory addressing mode; default to indexed.
        return AddressingPolicy::INDEXED;
    }
    return config.addressing_policy;
}

int x86BytesPerOp(ISAMode mode) {
    if (mode == ISAMode::SCALAR) {
        return 8;
    }
    if (mode == ISAMode::SSE2) {
        return 16;
    }
    return (mode == ISAMode::AVX512) ? 64 : 32;
}

const char* x86VectorRegPrefix(ISAMode mode) {
    if (mode == ISAMode::AVX512) return "zmm";
    if (mode == ISAMode::SSE2) return "xmm";
    return "ymm";
}

const char* x86VectorLoadInstr(ISAMode mode) {
    return (mode == ISAMode::SSE2) ? "movupd" : "vmovupd";
}

const char* x86VectorStoreInstr(ISAMode mode, bool nontemporal) {
    if (mode == ISAMode::SSE2) {
        return nontemporal ? "movntpd" : "movupd";
    }
    return nontemporal ? "vmovntpd" : "vmovupd";
}

}

static const char* getScalarRegName(int reg) {
    static const char* regs[] = {"rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r13", "r14"};
    return regs[reg % 9];
}

std::string X86Assembler::generateLoad(int offset, int reg) const {
    std::ostringstream oss;
    AddressingPolicy policy = resolveAddressingPolicy(config_);

    if (config_.isa_mode == ISAMode::SCALAR) {
        if (policy == AddressingPolicy::POST_INCREMENT) {
            oss << "        \"movq      (%%r11), %%" << getScalarRegName(reg) << ";\\n\"\n"
                << "        \"addq      $8, %%r11;\\n\"\n";
        } else {
            oss << "        \"movq      " << offset << "(%%r11,%%rbx,8), %%" << getScalarRegName(reg) << ";\\n\"\n";
        }
    } else {
        const char* instr = x86VectorLoadInstr(config_.isa_mode);
        const char* prefix = x86VectorRegPrefix(config_.isa_mode);
        if (policy == AddressingPolicy::POST_INCREMENT) {
            int bytes = x86BytesPerOp(config_.isa_mode);
            oss << "        \"" << instr << "   (%%r11), %%" << prefix << reg << ";\\n\"\n"
                << "        \"addq      $" << bytes << ", %%r11;\\n\"\n";
        } else {
            oss << "        \"" << instr << "   " << offset << "(%%r11,%%rbx,8), %%" << prefix << reg << ";\\n\"\n";
        }
    }
    return oss.str();
}

std::string X86Assembler::generateStore(int offset, int reg) const {
    std::ostringstream oss;
    AddressingPolicy policy = resolveAddressingPolicy(config_);

    if (config_.isa_mode == ISAMode::SCALAR) {
        const char* instr = config_.use_nontemporal_stores ? "movnti" : "movq";
        if (policy == AddressingPolicy::POST_INCREMENT) {
            oss << "        \"" << instr << "    %%" << getScalarRegName(reg) << ", (%%r10);\\n\"\n"
                << "        \"addq      $8, %%r10;\\n\"\n";
        } else {
            oss << "        \"" << instr << "    %%" << getScalarRegName(reg) << ", " << offset << "(%%r10,%%rbx,8);\\n\"\n";
        }
    } else {
        const char* instr = x86VectorStoreInstr(config_.isa_mode, config_.use_nontemporal_stores);
        const char* prefix = x86VectorRegPrefix(config_.isa_mode);
        if (policy == AddressingPolicy::POST_INCREMENT) {
            int bytes = x86BytesPerOp(config_.isa_mode);
            oss << "        \"" << instr << "  %%" << prefix << reg << ", (%%r10);\\n\"\n"
                << "        \"addq      $" << bytes << ", %%r10;\\n\"\n";
        } else {
            oss << "        \"" << instr << "  %%" << prefix << reg << ", " << offset << "(%%r10,%%rbx,8);\\n\"\n";
        }
    }
    return oss.str();
}

std::string X86Assembler::generateLoopControl(int increment, int labelId) const {
    std::ostringstream oss;
    oss << "\n        \"//-----------------------------------------------\\n\"\n"
        << "\n"
        << "        \"add       $" << (increment / 8) << ", %%rbx;\\n\"\n"
        << "\n"
        << "        \"cmp       %%r12, %%rbx;\\n\"\n"
        << "\n"
        << "        \"jb        ..L_" << labelId << ";\\n\"\n";
    return oss.str();
}

std::string X86Assembler::generatePause() const {
    // Avoid function call overhead for pause==0 by inlining the delay loop.
    return "        \"movl      (%%r15), %%edi;\\n\"\n"
           "        \"testl     %%edi, %%edi;\\n\"\n"
           "        \"jz        2f;\\n\"\n"
           "        \"1:\\n\"\n"
           "        \"nop;\\n\"\n"
           "        \"decl      %%edi;\\n\"\n"
           "        \"jnz       1b;\\n\"\n"
           "        \"2:\\n\"\n";
}

std::string X86Assembler::generateHeader() const {
    std::ostringstream oss;
    oss << "/*\n"
        << " * Generated by Mess Kernel Generator (x86)\n"
        << " * Mode: MultiSequential access\n"
        << " */\n\n"
        << "#include <stdio.h>\n"
        << "#include <unistd.h>\n"
        << "#include \"utils.h\"\n\n"
        << "void print_usage(char *argv[], char* usage)\n"
        << "{\n"
        << "    fprintf(stderr,\"Usage: %s %s\", argv[0], usage);\n"
        << "}\n\n";
    return oss.str();
}

std::string X86Assembler::generateRegisterSetup() const {
    return "    register double *a asm(\"r10\");\n"
           "    a = a_array;\n"
           "    register double *b asm(\"r11\");\n"
           "    b = b_array;\n"
           "    register ssize_t i asm(\"rbx\");\n"
           "    i = 0;\n"
           "    register ssize_t n asm(\"r12\");\n"
           "    n = *array_size;\n"
           "    register int *p asm(\"r15\");\n"
           "    p = pause;\n\n";
}

std::string X86Assembler::generateVectorRegisterInit() const {
    if (config_.isa_mode == ISAMode::SCALAR) {
        return "";
    }
    if (config_.isa_mode == ISAMode::AVX512) {
        return "        \"vpxorq %%zmm1, %%zmm1, %%zmm1;\\n\"\n\n";
    }
    if (config_.isa_mode == ISAMode::SSE2) {
        return "        \"xorpd %%xmm1, %%xmm1;\\n\"\n\n";
    }
    return "        \"vxorpd %%ymm1, %%ymm1, %%ymm1;\\n\"\n\n";
}

std::string X86Assembler::generateFooter() const {
    return "";
}

std::string X86Assembler::generateAsmStart() const {
    return "    asm volatile (\n";
}

std::string X86Assembler::generateAsmEnd() const {
    std::ostringstream oss;
    // The loop changes i, and post-increment addressing changes a and b.
    // Explicit outputs prevent the compiler from reusing their initial values.
    oss << "      : \"+r\" (a), \"+r\" (b), \"+r\" (i)\n"
        << "      : \"r\" (n), \"r\" (p)\n"
        << "      : \"rdi\", \"memory\", \"cc\"";
    if (config_.isa_mode == ISAMode::SCALAR) {
        const int count = config_.single_registers ? 1 :
            std::max(1, std::min(config_.num_simd_registers, 9));
        for (int reg = 0; reg < count; ++reg) {
            const std::string name = getScalarRegName(reg);
            if (name != "rdi") oss << ", \"" << name << "\"";
        }
    } else {
        const int limit = config_.isa_mode == ISAMode::AVX512 ? 32 : 16;
        // Register 1 is initialized even when the memory operations use only 0.
        const int count = std::max(2, config_.single_registers ? 1 :
            std::max(1, std::min(config_.num_simd_registers, limit)));
        for (int reg = 0; reg < count; ++reg) {
            oss << ", \"" << x86VectorRegPrefix(config_.isa_mode) << reg << "\"";
        }
    }
    oss << "\n    );\n";
    return oss.str();
}

std::string X86Assembler::getPointerChaseInstruction() const {
    return "        \"mov (%%rbx,%%rax), %%rax;\"";
}

std::string X86Assembler::generatePointerChaseBurstLoop() const {
    return R"(
        __asm__ __volatile__ (
            "start_loop_%=:\n"
            #include "loop.h"
            "dec %%rcx;\n"
            "jnz start_loop_%=;\n"
            : "+a" (current_offset), "=c" (dummy_rcx)
            : "b" (array), "c" (BURST_ITERS)
            : "cc", "memory"
        );
)";
}

std::string X86Assembler::generateNopFile() const {
    return R"(#include <stdlib.h>
#include <stdio.h>

int nop(int *ntimes) {
	unsigned int i  = *ntimes;
        if ( !i ) {
            return 0;
        } else {
            asm(
                "mov %0, %%ecx;\n"
                "the_loop%=:\n"
                "nop;\n"
                "dec %%ecx;\n"
                "jnz the_loop%=;\n"
                :
                : "r" (i)
                :"ecx"
            );
        }

	return 0;
}

int nop_(int *ntimes)
{
    return nop(ntimes);
}
)";
}


// Random access methods implementation
std::string X86Assembler::generateRandomHeader(const KernelConfigRand& /*config*/) const {
    std::ostringstream oss;
    oss << "/*\n"
        << " * Generated by Mess Kernel Generator (x86)\n"
        << " * Mode: Random access with LCG\n"
        << " */\n\n"
        << "#include <stdio.h>\n"
        << "#include <unistd.h>\n"
        << "#include \"utils.h\"\n\n"
        << "void print_usage(char *argv[], char* usage)\n"
        << "{\n"
        << "    fprintf(stderr,\"Usage: %s %s\", argv[0], usage);\n"
        << "}\n\n";
    return oss.str();
}

std::string X86Assembler::generateRandomRegisterSetup() const {
    std::ostringstream oss;
    oss << "    register double *a asm(\"r10\");\n"
        << "    a = a_array;\n"
        << "    register double *b asm(\"r11\");\n"
        << "    b = b_array;\n\n"
        << "    register ssize_t i asm(\"rbx\");\n"
        << "    i = 0;\n"
        << "    register ssize_t n asm(\"r12\");\n"
        << "    n = *array_size;\n"
        << "    register int *p asm(\"r15\");\n"
        << "    p = pause;\n"
        << "    register int s asm(\"rcx\");\n"
        << "    s = shift_amount;\n\n";
    return oss.str();
}

std::string X86Assembler::generateRandomConstantInitialization(const KernelConfigRand& config) const {
    std::ostringstream oss;
    ISAMode mode = (config.isa_mode == ISAMode::AUTO) ? config_.isa_mode : config.isa_mode;
    const int mode_max_regs = (mode == ISAMode::AVX512) ? 32 : ((mode == ISAMode::SCALAR) ? 1 : 16);
    int max_regs = config.single_registers ? 1 : std::max(1, std::min(config.num_simd_registers, mode_max_regs));
    oss << "        \"movabsq $" << config.lcg_multiplier << ", %%rdx;\\n\"\n"
        << "        \"movabsq $" << config.lcg_addend << ", %%r9;\\n\"\n"
        << "        \"movabsq $" << config.bit_mask_63 << ", %%r14;\\n\"\n"
        << "        \"movabsq $1, %%rsi;\\n\"\n";
    if (mode != ISAMode::SCALAR) {
        if (mode == ISAMode::AVX512) {
            for (int reg = 0; reg < max_regs; ++reg) {
                oss << "        \"vpxorq %%zmm" << reg << ", %%zmm" << reg << ", %%zmm" << reg << ";\\n\"\n";
            }
        } else if (mode == ISAMode::SSE2) {
            for (int reg = 0; reg < max_regs; ++reg) {
                oss << "        \"xorpd %%xmm" << reg << ", %%xmm" << reg << ";\\n\"\n";
            }
        } else {
            for (int reg = 0; reg < max_regs; ++reg) {
                oss << "        \"vxorpd %%ymm" << reg << ", %%ymm" << reg << ", %%ymm" << reg << ";\\n\"\n";
            }
        }
    }
    return oss.str();
}

std::string X86Assembler::generateRandomLCGBlock(bool is_read, int reg, const KernelConfigRand& config) const {
    std::ostringstream oss;
    ISAMode mode = (config.isa_mode == ISAMode::AUTO) ? config_.isa_mode : config.isa_mode;
    
    oss << "        \"movq %%rsi, %%rax\\n\"\n"
        << "        \"imulq   %%rdx, %%rax        \\n\"\n"
        << "        \"addq    %%r9, %%rax       \\n\"\n"
        << "        \"andq %%r14, %%rax\\n\"\n"
        << "        \"movq %%rax, %%rsi\\n\"\n"
        << "        \"movq %%rax, %%r13\\n\"\n"
        << "        \"shrq %%cl, %%r13\\n\"\n";
    
    if (mode == ISAMode::SCALAR) {
        // Keep random scalar data register fixed to avoid clashing with
        // LCG/state/control registers (rcx/rdx/r9/r13/r14/rsi/...).
        const char* scalar_reg = "r8";
        if (is_read) {
            oss << "        \"movq     (%%r10,%%r13,8), %%" << scalar_reg << ";\\n\"\n";
        } else {
            const char* instr = config.use_nontemporal_stores ? "movnti" : "movq";
            oss << "        \"" << instr << "     %%" << scalar_reg << ", (%%r10,%%r13,8);\\n\"\n";
        }
    } else {
        const char* prefix = x86VectorRegPrefix(mode);
        const char* load_instr = x86VectorLoadInstr(mode);
        const char* store_instr = x86VectorStoreInstr(mode, config.use_nontemporal_stores);
        if (is_read) {
            oss << "        \"" << load_instr << "  (%%r10,%%r13,8), %%" << prefix << reg << ";\\n\"\n";
        } else {
            oss << "        \"" << store_instr << "  %%" << prefix << reg << ", (%%r10,%%r13,8);\\n\"\n";
        }
    }
    
    return oss.str();
}

std::string X86Assembler::generateRandomPause() const {
    return generatePause();
}

std::string X86Assembler::generateRandomLoopControl(int increment, int ratio) const {
    std::ostringstream oss;
    oss << "\n        \"//-----------------------------------------------\\n\"\n"
        << "\n"
        << "        \"add       $" << increment << ", %%rbx;\\n\"\n"
        << "\n"
        << "        \"cmp       %%r12, %%rbx;\\n\"\n"
        << "\n"
        << "        \"jb        ..L_" << ratio << ";\\n\"\n";
    return oss.str();
}

std::string X86Assembler::generateRandomClobbers(const KernelConfigRand& config) const {
    std::ostringstream oss;
    ISAMode mode = (config.isa_mode == ISAMode::AUTO) ? config_.isa_mode : config.isa_mode;
    const int mode_max_regs = (mode == ISAMode::AVX512) ? 32 : ((mode == ISAMode::SCALAR) ? 1 : 16);
    int max_regs = config.single_registers ? 1 : std::max(1, std::min(config.num_simd_registers, mode_max_regs));
    if (mode == ISAMode::SCALAR) {
        return "        \"rax\", \"rdx\", \"r8\", \"r9\", \"r13\", \"r14\", \"rsi\", \"rdi\"";
    }
    oss << "        \"rax\", \"rdx\", \"r9\", \"r13\", \"r14\", \"rsi\", \"rdi\"";
    const char* prefix = x86VectorRegPrefix(mode);
    for (int reg = 0; reg < max_regs; ++reg) {
        oss << ", \"" << prefix << reg << "\"";
    }
    return oss.str();
}

std::string X86Assembler::generateRandomAsmEnd(const KernelConfigRand& config) const {
    return "      : \"+r\" (i)\n"
           "      : \"r\" (a), \"r\" (b), \"r\" (n), \"r\" (p), \"r\" (s)\n"
           "      : " + generateRandomClobbers(config) + ", \"memory\", \"cc\"\n"
           "    );\n";
}

