# Do not attribute source archives nested in another checkout to their parent.
set(revision unversioned)
if(EXISTS "${ROOT}/.git")
    execute_process(COMMAND git -C "${ROOT}" rev-parse --verify HEAD
        OUTPUT_VARIABLE hash OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE status)
    if(status EQUAL 0)
        execute_process(COMMAND git -C "${ROOT}" status --porcelain --untracked-files=normal
            OUTPUT_VARIABLE changes RESULT_VARIABLE status)
        if(status EQUAL 0)
            set(revision "${hash}")
            if(changes)
                string(APPEND revision "-dirty")
            endif()
        endif()
    endif()
endif()
file(CONFIGURE OUTPUT "${OUTPUT}" CONTENT "#define YR_CRASH_REVISION \"@revision@\"\n" @ONLY)
