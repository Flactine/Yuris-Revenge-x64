# SPDX-License-Identifier: GPL-3.0-or-later
# Check the final image: SDK headers and libraries can add imports even
# without a direct call from game code. Strings used by GetProcAddress are OK.
# Keep the delay-import section heading stable on localized VS installs.
execute_process(COMMAND "${CMAKE_COMMAND}" -E env VSLANG=1033 "${LINKER}" /dump /nologo /imports "${IMAGE}"
    OUTPUT_VARIABLE imports COMMAND_ERROR_IS_FATAL ANY)
string(TOLOWER "${imports}" imports)
if(NOT imports MATCHES "kernel32[.]dll" OR NOT imports MATCHES "createfilew[\r\n]")
    message(FATAL_ERROR "Cannot verify the legacy file path in ${IMAGE}")
endif()
set(modern_exports createfile2 getdpiforwindow getdpiforsystem getsystemmetricsfordpi
    setprocessdpiawarenesscontext setthreaddpiawarenesscontext getwindowdpiawarenesscontext
    adjustwindowrectexfordpi setdialogdpichangebehavior cabinet[.]dll setthreaddescription
    getsystemtimepreciseasfiletime d3d11[.]dll dxgi[.]dll d3d9[.]dll)
list(JOIN modern_exports "|" forbidden)
if(imports MATCHES "[ \t](${forbidden})[ \t\r\n]")
    message(FATAL_ERROR "Unexpected down-level dependency: ${CMAKE_MATCH_1}")
endif()
if(imports MATCHES "d3dcompiler(_[0-9]+)?[.]dll")
    message(FATAL_ERROR "Unexpected runtime shader compiler dependency in ${IMAGE}")
endif()
if(STATIC_MEDIA)
    # Inspect both normal and delayed import tables after the final link.
    if(imports MATCHES "[ \t](lib)?(avcodec|avformat|avutil|swscale|swresample|avfilter|avdevice|postproc)(-[0-9]+)?[.]dll[\r\n]")
        message(FATAL_ERROR "Static FFmpeg build still imports ${CMAKE_MATCH_0}")
    endif()
elseif(MEDIA)
    # Check each of the five SDK components before accepting the image.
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
