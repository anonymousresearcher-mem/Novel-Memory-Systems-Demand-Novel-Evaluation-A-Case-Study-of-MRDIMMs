from setuptools import setup, find_packages

def read_requirements():
    with open('requirements.txt', 'r') as req_file:
        return req_file.read().splitlines()

setup(
    name='profet',
    version='0.1',
    packages=find_packages(where='src/'),
    package_dir={'': 'src/'},
    install_requires=read_requirements(),
    entry_points={
        'console_scripts': [
            # Create command-line scripts, define them here
            'profet=profet.run:main',
        ],
    },
    # Add other metadata about the package
    # author='Your Name',
    # author_email='your.email@example.com',
    # description='A description of your package',
    # long_description=open('README.md').read(),
    # long_description_content_type="text/markdown",
    # url='https://github.com/yourusername/profet',
    classifiers=[
        'Programming Language :: Python :: 3',
        'License :: OSI Approved :: BSD License',
        'Operating System :: OS Independent',
    ],
    python_requires='>=3.6',
)