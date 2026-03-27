import os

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

os.system("del /Q lib\\*")

for file in os.listdir(source_files):
	command = f"clang++ {compiler_options_string} {source_files+file} -o lib/{file.replace('.cpp', '.o')} {include_directories_string}"
	os.system(command)

os.system("ar rcs lib/libove.a lib/*.o")