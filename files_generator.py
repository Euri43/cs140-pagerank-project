#!/usr/bin/env python3
"""
CS 140 Project 2 - Files Generator
Generates directory structures with files for testing PageRank implementation.

Usage: python3 files_generator.py <MAX_FILES> <MAX_DIRS> <MAX_DEPTH> <DIR_STRUCTURE>

Arguments:
    MAX_FILES: Maximum number of files per directory (1-10)
    MAX_DIRS: Maximum number of subdirectories per directory (1-10)
    MAX_DEPTH: Maximum depth of directory tree (1-10)
    DIR_STRUCTURE: Type of structure (forest, connected, full, random)
"""

import os
import sys
import random
import shutil
import string


class FileInfo:
    """Class to store information about a file."""
    def __init__(self, path, name, directory):
        self.path = path  # Full path from current directory
        self.name = name  # Just the filename (e.g., file_0.abc)
        self.directory = directory  # Parent directory path
        self.relative = os.path.relpath(path, 'files')  # Relative to files/


class FilesGenerator:
    """Generates file structures for testing."""
    
    def __init__(self, max_files, max_dirs, max_depth, dir_structure):
        self.max_files = max_files
        self.max_dirs = max_dirs
        self.max_depth = max_depth
        self.dir_structure = dir_structure
        
        self.file_counter = 0  # Global file counter
        self.dir_counter = 0   # Global directory counter
        self.all_files = []    # List of all FileInfo objects
        self.directories = []  # List of all directory paths
    
    def get_random_extension(self):
        """Generate a random 3-letter file extension."""
        return ''.join(random.choices(string.ascii_lowercase, k=3))
    
    def create_directory_structure(self, base_path, current_depth):
        """
        Recursively create directory structure.
        
        Args:
            base_path: Current directory path
            current_depth: Current depth level (1-indexed as per spec)
        """
        # Add this directory to the list
        self.directories.append(base_path)
        
        # Stop if we've reached max depth
        if current_depth >= self.max_depth:
            return
        
        # Create random number of subdirectories (0 to max_dirs)
        num_subdirs = random.randint(0, self.max_dirs)
        
        for _ in range(num_subdirs):
            # Name subdirectory as dir_XXX where XXX is the counter
            dir_name = f"dir_{self.dir_counter}"
            self.dir_counter += 1
            
            dir_path = os.path.join(base_path, dir_name)
            os.makedirs(dir_path, exist_ok=True)
            
            # Recursively create subdirectories
            self.create_directory_structure(dir_path, current_depth + 1)
    
    def create_files_in_directories(self):
        """
        Create files in each directory.
        Each file is named file_XXX.EXT where XXX is a global counter.
        """
        for directory in self.directories:
            # Create random number of files (0 to max_files)
            num_files = random.randint(0, self.max_files)
            
            for _ in range(num_files):
                # Generate random 3-letter extension
                extension = self.get_random_extension()
                
                # Name file as file_XXX.EXT where XXX is the counter
                file_name = f"file_{self.file_counter}.{extension}"
                self.file_counter += 1
                
                file_path = os.path.join(directory, file_name)
                
                # Create empty file (content will be added later)
                with open(file_path, 'w') as f:
                    f.write("")
                
                # Store file information
                file_info = FileInfo(file_path, file_name, directory)
                self.all_files.append(file_info)
    
    def get_files_in_same_directory(self, target_file):
        """Get all files in the same directory as target_file (excluding itself)."""
        return [f for f in self.all_files 
                if f.directory == target_file.directory and f.name != target_file.name]
    
    def generate_forest_structure(self):
        """
        Forest structure: Files can only mention other files in the same directory.
        The number of files mentioned must be random.
        """
        for file_info in self.all_files:
            same_dir_files = self.get_files_in_same_directory(file_info)
            
            if same_dir_files:
                # Random number of files to mention (0 to all files in same directory)
                num_to_mention = random.randint(0, len(same_dir_files))
                mentioned_files = random.sample(same_dir_files, num_to_mention)
                
                # Write mentioned filenames to the file (space-separated)
                with open(file_info.path, 'w') as f:
                    content = ' '.join([mf.name for mf in mentioned_files])
                    f.write(content)
    
    def generate_connected_structure(self):
        """
        Connected structure: Each file must mention at least one other file,
        and each file must be mentioned by at least one other file.
        The number of files mentioned is random (from 1 to total number of files).
        """
        if len(self.all_files) < 2:
            # Not enough files to create connections
            return
        
        # Track who mentions whom
        mentions = {f.name: [] for f in self.all_files}  # who this file mentions
        mentioned_by = {f.name: [] for f in self.all_files}  # who mentions this file
        
        # First pass: ensure each file mentions at least one other file
        for file_info in self.all_files:
            other_files = [f for f in self.all_files if f.name != file_info.name]
            
            # Random number from 1 to total number of files (excluding self)
            num_to_mention = random.randint(1, len(other_files))
            mentioned = random.sample(other_files, num_to_mention)
            
            mentions[file_info.name] = [f.name for f in mentioned]
            
            # Track reverse mapping
            for m in mentioned:
                mentioned_by[m.name].append(file_info.name)
        
        # Second pass: ensure each file is mentioned by at least one other file
        for file_info in self.all_files:
            if not mentioned_by[file_info.name]:
                # This file is not mentioned by anyone, make someone mention it
                other_files = [f for f in self.all_files if f.name != file_info.name]
                mentioner = random.choice(other_files)
                
                # Add this file to mentioner's list if not already there
                if file_info.name not in mentions[mentioner.name]:
                    mentions[mentioner.name].append(file_info.name)
        
        # Write content to files
        for file_info in self.all_files:
            with open(file_info.path, 'w') as f:
                content = ' '.join(mentions[file_info.name])
                f.write(content)
    
    def generate_full_structure(self):
        """
        Full structure: Each file mentions all other files.
        """
        for file_info in self.all_files:
            # Get all other files (excluding self)
            other_files = [f for f in self.all_files if f.name != file_info.name]
            
            # Write all other filenames to the file
            with open(file_info.path, 'w') as f:
                content = ' '.join([f.name for f in other_files])
                f.write(content)
    
    def generate_random_structure(self):
        """
        Random structure: Each file can mention X files where X is random 
        from 0 to total number of files (excluding itself).
        """
        for file_info in self.all_files:
            other_files = [f for f in self.all_files if f.name != file_info.name]
            
            if other_files:
                # Random number from 0 to all other files
                num_to_mention = random.randint(0, len(other_files))
                mentioned_files = random.sample(other_files, num_to_mention)
                
                # Write mentioned filenames to the file
                with open(file_info.path, 'w') as f:
                    content = ' '.join([mf.name for mf in mentioned_files])
                    f.write(content)
    
    def generate(self):
        """Main generation method."""
        # Step 1: Remove existing files directory if it exists
        if os.path.exists('files'):
            shutil.rmtree('files')
        
        # Create files directory
        os.makedirs('files', exist_ok=True)
        print(f"Created files/ directory")
        
        # Step 2: Create directory structure starting at level 1
        print(f"Generating directory structure (max_depth={self.max_depth}, max_dirs={self.max_dirs})...")
        self.create_directory_structure('files', 1)
        print(f"  Created {len(self.directories)} directories (including files/)")
        
        # Step 3: Create files in all directories
        print(f"Creating files (max_files={self.max_files} per directory)...")
        self.create_files_in_directories()
        print(f"  Created {len(self.all_files)} files")
        
        if len(self.all_files) == 0:
            print("\nWARNING: No files were created. Try increasing MAX_FILES or MAX_DIRS.")
            return
        
        # Step 4: Generate content based on structure type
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
        
        # Show sample of generated files
        print(f"\nSample files generated:")
        for i, f in enumerate(self.all_files[:5]):
            print(f"  {f.relative}")
            if i == 4 and len(self.all_files) > 5:
                print(f"  ... and {len(self.all_files) - 5} more")
                break
        
        print(f"\nYou can now run: ./multithreaded <num_threads> {self.dir_structure}")


def validate_arguments(max_files, max_dirs, max_depth, dir_structure):
    """Validate command-line arguments."""
    if not (1 <= max_files <= 10):
        print("ERROR: MAX_FILES must be between 1 and 10")
        return False
    
    if not (1 <= max_dirs <= 10):
        print("ERROR: MAX_DIRS must be between 1 and 10")
        return False
    
    if not (1 <= max_depth <= 10):
        print("ERROR: MAX_DEPTH must be between 1 and 10")
        return False
    
    valid_structures = ['forest', 'connected', 'full', 'random']
    if dir_structure not in valid_structures:
        print(f"ERROR: DIR_STRUCTURE must be one of: {', '.join(valid_structures)}")
        return False
    
    return True


def main():
    """Main function."""
    # Check arguments
    if len(sys.argv) != 5:
        print("Usage: python3 files_generator.py <MAX_FILES> <MAX_DIRS> <MAX_DEPTH> <DIR_STRUCTURE>")
        print("\nArguments:")
        print("  MAX_FILES: Maximum files per directory (1-10)")
        print("  MAX_DIRS: Maximum subdirectories per directory (1-10)")
        print("  MAX_DEPTH: Maximum depth of directory tree (1-10)")
        print("  DIR_STRUCTURE: Type of structure (forest, connected, full, random)")
        print("\nExample:")
        print("  python3 files_generator.py 5 3 3 connected")
        sys.exit(1)
    
    # Parse arguments
    try:
        max_files = int(sys.argv[1])
        max_dirs = int(sys.argv[2])
        max_depth = int(sys.argv[3])
        dir_structure = sys.argv[4].lower()
    except ValueError:
        print("ERROR: MAX_FILES, MAX_DIRS, and MAX_DEPTH must be integers")
        sys.exit(1)
    
    # Validate arguments
    if not validate_arguments(max_files, max_dirs, max_depth, dir_structure):
        sys.exit(1)
    
    # Create generator and run
    generator = FilesGenerator(max_files, max_dirs, max_depth, dir_structure)
    generator.generate()


if __name__ == "__main__":
    main()