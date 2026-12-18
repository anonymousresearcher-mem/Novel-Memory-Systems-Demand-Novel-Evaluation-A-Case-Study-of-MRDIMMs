import pandas
from os import path

def load_cpi(profiling_dir):
    cpi_file_path = path.join(profiling_dir, 'average_cpi.csv')
    if not path.exists(cpi_file_path):
        # File does not exist. Try to create it from traces. Fail if not possible.
        # TODO: Complete implementation
        print(f"ERROR: CPI file missing - {cpi_file_path}")
        exit()
    else:
        df = pandas.read_csv(cpi_file_path, sep=r'\s+', index_col='benchmark', comment='#')
        return df['CPI']
