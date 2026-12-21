# SPDX-License-Identifier: GPL-3.0-or-later
# Check the final image: SDK headers and libraries can add imports even
# without a direct call from game code. Strings used by GetProcAddress are OK.
execute_process(COMMAND "${LINKER}" /dump /nologo /imports "${IMAGE}"
    OUTPUT_VARIABLE imports COMMAND_ERROR_IS_FATAL ANY)
string(TOLOWER "${imports}" imports)
if(NOT imports MATCHES "kernel32[.]dll" OR NOT imports MATCHES "createfilew[\r\n]")
    message(FATAL_ERROR "Cannot verify the legacy file path in ${IMAGE}")
endif()
if(imports MATCHES "[ \t](createfile2|getdpiforwindow|adjustwindowrectexfordpi|setdialogdpichangebehavior|cabinet[.]dll|setthreaddescription|getsystemtimepreciseasfiletime)[ \t\r\n]")
    message(FATAL_ERROR "Unexpected down-level dependency: ${CMAKE_MATCH_1}")
endif()
if(MEDIA)
    # Check each of the five SDK components at build-test time only.
    string(FIND "${imports}" "section contains the following delay load imports:" offset)
    if(offset LESS 0)
        message(FATAL_ERROR "Expected delayed FFmpeg imports in ${IMAGE}")
    endif()
    string(SUBSTRING "${imports}" 0 ${offset} startup)
    string(SUBSTRING "${imports}" ${offset} -1 delayed)
    foreach(codec IN ITEMS avformat avcodec avutil swscale swresample)
        set(pattern "[ \t]${codec}-[0-9]+[.]dll[\r\n]")
        if(startup MATCHES "${pattern}" OR NOT delayed MATCHES "${pattern}")
            message(FATAL_ERROR "Missing or non-delayed import: ${codec}")
        endif()
    endforeach()
endif()
