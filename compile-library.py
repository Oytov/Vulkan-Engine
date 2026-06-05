import os
import json
import hashlib

HASH_FILE_PATH = "c_file_hashes.json"

def file_hash(path):
	with open(path, "r") as fp:
		data = fp.read()
	return hashlib.sha256(data.encode()).hexdigest()

compiler_options = [
	"g",
	"Wall",
	"Wextra",
	"fsanitize=address",
	"c"
]

source_files = "src/engine/"

include_directories = [
	"include",
	"D:\\Stuffs\\C_C++\\include",
	"C:\\VulkanSDK\\1.4.335.0\\Include",
	"D:\\Stuffs\\C_C++\\glfw-3.4.bin.WIN64\\include"
]

def command_section_constructor(prefix: str, option_list: list) -> str:
	return prefix + (" " + prefix).join(option_list)

# Construct command
compiler_options_string		= command_section_constructor("-", compiler_options)
include_directories_string	= command_section_constructor("-I", include_directories)

# Get file hashes
try:
	with open(HASH_FILE_PATH, "r") as fp:
		data = json.load(fp)

except Exception as e:
	print(e)
	data = {}

for file in os.listdir(source_files):
	curr_hash = file_hash(source_files+file)
	if data.get(file) == curr_hash:
		continue

	print("Compiling", file)
	data[file] = curr_hash

	command = f"clang++ {compiler_options_string} {source_files+file} -o lib/{file.replace('.cpp', '.o')} {include_directories_string}"
	os.system(command)

# Write file hashes
with open(HASH_FILE_PATH, "w") as fp:
	json.dump(data, fp, indent="\t")

os.system("ar rcs lib/libove.a lib/*.o")