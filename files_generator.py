#!/usr/bin/env python3

import os
import sys
import random
import shutil
import string

class FileInfo:
    """Class to store information about a file."""
    def __init__(self, path, name, directory):
        self.path = path
        self.name = name
        self.directory = directory
        self.relative = os.path.relpath(path, 'files')  # Relative to files/

class FilesGenerator:
    """Generates file structures for testing."""
    def __init__(self, max_files, max_dirs, max_depth, dir_structure, seed=None):
        self.max_files = max_files
        self.max_dirs = max_dirs
        self.max_depth = max_depth
        self.dir_structure = dir_structure
        self.seed = seed  # Optional seed for reproducibility

        self.file_counter = 0  # Global file counter
        self.dir_counter = 0   # Global directory counter
        self.all_files = []    # List of all FileInfo objects
        self.directories = []  # List of all directory paths

    def get_random_extension(self):
        """Generate a random 3-letter file extension."""
        return ''.join(random.choices(string.ascii_lowercase, k=3))

    def create_directory_structure(self, base_path, current_depth):
        """Recursively create directory structure."""
        self.directories.append(base_path)
        if current_depth >= self.max_depth:
            return
        num_subdirs = random.randint(0, self.max_dirs)
        for _ in range(num_subdirs):
            dir_name = f"dir_{self.dir_counter:03d}"
            self.dir_counter += 1
            dir_path = os.path.join(base_path, dir_name)
            os.makedirs(dir_path, exist_ok=True)
            self.create_directory_structure(dir_path, current_depth + 1)

    def create_files_in_directories(self):
        """Create files in each directory."""
        for directory in self.directories:
            num_files = random.randint(0, self.max_files)
            for _ in range(num_files):
                extension = self.get_random_extension()
                file_name = f"file_{self.file_counter:03d}.{extension}"
                self.file_counter += 1
                file_path = os.path.join(directory, file_name)
                with open(file_path, 'w') as f:
                    f.write("")
                self.all_files.append(FileInfo(file_path, file_name, directory))

    def get_files_in_same_directory(self, target_file):
        """Get all files in the same directory as target_file (excluding itself)."""
        return [f for f in self.all_files if f.directory == target_file.directory and f.name != target_file.name]

    def generate_forest_structure(self):
        """Files mention only files in the same directory."""
        for file_info in self.all_files:
            same_dir_files = self.get_files_in_same_directory(file_info)
            if same_dir_files:
                num_to_mention = random.randint(0, len(same_dir_files))
                mentioned_files = random.sample(same_dir_files, num_to_mention)
                with open(file_info.path, 'w') as f:
                    f.write(' '.join([mf.name for mf in mentioned_files]))

    def generate_connected_structure(self):
        """Each file mentions at least one other file and is mentioned at least once."""
        if len(self.all_files) < 2:
            return
        mentions = {f.name: [] for f in self.all_files}
        mentioned_by = {f.name: [] for f in self.all_files}
        for file_info in self.all_files:
            other_files = [f for f in self.all_files if f.name != file_info.name]
            num_to_mention = random.randint(1, len(other_files))
            mentioned = random.sample(other_files, num_to_mention)
            mentions[file_info.name] = [f.name for f in mentioned]
            for m in mentioned:
                mentioned_by[m.name].append(file_info.name)
        for file_info in self.all_files:
            if not mentioned_by[file_info.name]:
                other_files = [f for f in self.all_files if f.name != file_info.name]
                mentioner = random.choice(other_files)
                if file_info.name not in mentions[mentioner.name]:
                    mentions[mentioner.name].append(file_info.name)
        for file_info in self.all_files:
            with open(file_info.path, 'w') as f:
                f.write(' '.join(mentions[file_info.name]))

    def generate_full_structure(self):
        """Each file mentions all other files."""
        for file_info in self.all_files:
            other_files = [f for f in self.all_files if f.name != file_info.name]
            with open(file_info.path, 'w') as f:
                f.write(' '.join([f.name for f in other_files]))

    def generate_random_structure(self):
        """Each file can mention random files."""
        for file_info in self.all_files:
            other_files = [f for f in self.all_files if f.name != file_info.name]
            if other_files:
                num_to_mention = random.randint(0, len(other_files))
                mentioned_files = random.sample(other_files, num_to_mention)
                with open(file_info.path, 'w') as f:
                    f.write(' '.join([mf.name for mf in mentioned_files]))

    def generate(self):
        """Main generation method."""
        if self.seed is not None:
            random.seed(self.seed)  # Seed random for reproducibility

        # Handle TEST_1 structure for sanity check
        if self.dir_structure == 'test_1':
            if os.path.exists('files'):
                shutil.rmtree('files')
            os.makedirs('files', exist_ok=True)
            test_file_path = os.path.join('files', 'test.txt')
            with open(test_file_path, 'w') as f:
                f.write("hello world")
            print(f"\n✓ Successfully generated TEST_1 structure!")
            return

        if os.path.exists('files'):
            shutil.rmtree('files')
        os.makedirs('files', exist_ok=True)
        print(f"Created files/ directory")

        print(f"Generating directory structure (max_depth={self.max_depth}, max_dirs={self.max_dirs})...")
        self.create_directory_structure('files', 1)
        print(f"  Created {len(self.directories)} directories (including files/)")

        print(f"Creating files (max_files={self.max_files} per directory)...")
        self.create_files_in_directories()
        print(f"  Created {len(self.all_files)} files")

        if len(self.all_files) == 0:
            print("\nWARNING: No files were created. Try increasing MAX_FILES or MAX_DIRS.")
            return

        print(f"Generating {self.dir_structure} structure links...")
        if self.dir_structure == 'forest':
            self.generate_forest_structure()
        elif self.dir_structure == 'connected':
            self.generate_connected_structure()
        elif self.dir_structure == 'full':
            self.generate_full_structure()
        elif self.dir_structure == 'random':
            self.generate_random_structure()

        print(f"\n✓ Successfully generated {self.dir_structure} structure!")
        print(f"  Total directories: {len(self.directories)}")
        print(f"  Total files: {len(self.all_files)}")

        print(f"\nSample files generated:")
        for i, f in enumerate(self.all_files[:5]):
            print(f"  {f.relative}")
            if i == 4 and len(self.all_files) > 5:
                print(f"  ... and {len(self.all_files) - 5} more")
                break

        print(f"\nYou can now run: ./multithreaded <num_threads> {self.dir_structure}")

def validate_arguments(max_files, max_dirs, max_depth, dir_structure):
    if not (1 <= max_files <= 10):
        print("ERROR: MAX_FILES must be between 1 and 10, inclusive")
        return False
    if not (1 <= max_dirs <= 10):
        print("ERROR: MAX_DIRS must be between 1 and 10, inclusive")
        return False
    if not (1 <= max_depth <= 10):
        print("ERROR: MAX_DEPTH must be between 1 and 10, inclusive")
        return False
    valid_structures = ['forest', 'connected', 'full', 'random']
    if dir_structure not in valid_structures and dir_structure != 'test_1':
        print(f"ERROR: DIR_STRUCTURE must be one of: {', '.join(valid_structures)}")
        return False
    return True

def main():
    if len(sys.argv) < 5 or len(sys.argv) > 6:
        print("Usage: python3 files_generator.py <MAX_FILES> <MAX_DIRS> <MAX_DEPTH> <DIR_STRUCTURE> [SEED]")
        sys.exit(1)

    # Parse arguments
    try:
        max_files = int(sys.argv[1])
        max_dirs = int(sys.argv[2])
        max_depth = int(sys.argv[3])
        dir_structure = sys.argv[4].lower()
        seed_value = int(sys.argv[5]) if len(sys.argv) == 6 else 123456789  # default deterministic seed
    except ValueError:
        print("ERROR: MAX_FILES, MAX_DIRS, MAX_DEPTH, and SEED must be integers")
        sys.exit(1)

    if not validate_arguments(max_files, max_dirs, max_depth, dir_structure):
        sys.exit(1)

    # Set deterministic seed
    random.seed(seed_value)

    # Create generator and generate files
    generator = FilesGenerator(max_files, max_dirs, max_depth, dir_structure)
    generator.generate()

if __name__ == "__main__":
    main()
