import os

compiler_options = [
	"g",
	"Wall",
	"Wextra",
	"fsanitize=address"
]

source_files = [
	"src/*.cpp",
	"src/engine/*.cpp"
]

include_directories = [
	"include",
	"D:\\Stuffs\\C_C++\\include",
	"C:\\VulkanSDK\\1.4.335.0\\Include",
	"D:\\Stuffs\\C_C++\\glfw-3.4.bin.WIN64\\include"
]

library_directories = [
	"C:\\VulkanSDK\\1.4.335.0\\Lib",
	"D:\\Stuffs\\C_C++\\glfw-3.4.bin.WIN64\\lib-mingw-w64"
]

libraries = [
	"vulkan-1",
	"glfw3",
	"gdi32"
]

def command_section_constructor(prefix: str, option_list: list) -> str:
	return prefix + (" " + prefix).join(option_list)

# Construct command
compiler_options_string		= command_section_constructor("-", compiler_options)
source_files_string			= command_section_constructor("",   source_files)
include_directories_string	= command_section_constructor("-I", include_directories)
library_directories_string	= command_section_constructor("-L", library_directories)
libraries_string			= command_section_constructor("-l", libraries)

command = f"clang++ {compiler_options_string} {source_files_string} {include_directories_string} {library_directories_string} {libraries_string}"

os.system(command)