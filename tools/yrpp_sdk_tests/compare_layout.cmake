# SPDX-License-Identifier: GPL-3.0-or-later
execute_process(COMMAND "${C_ABI}" OUTPUT_VARIABLE c_rows COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CPP_ABI}" OUTPUT_VARIABLE cpp_rows COMMAND_ERROR_IS_FATAL ANY)
if(c_rows STREQUAL "" OR NOT c_rows STREQUAL cpp_rows)
    message(FATAL_ERROR "C and C++ service layouts disagree. Compare abi_c and abi_layout output.")
endif()
