# Builds tide-cs into OUT and runs every test folder of the C# front end with TIDEC.
execute_process(COMMAND "${DOTNET}" build "${SOURCE}/Cli" -c Release -o "${OUT}" --nologo -v q
    RESULT_VARIABLE built OUTPUT_VARIABLE said ERROR_VARIABLE said)
if(NOT built EQUAL 0)
    message(FATAL_ERROR "tide-cs didn't build:\n${said}")
endif()
# tests/: the spelling's own tests; tests/examples/: the docs' examples written in C#
foreach(folder "${SOURCE}/tests" "${SOURCE}/tests/examples")
    if(NOT IS_DIRECTORY "${folder}")
        continue()
    endif()
    execute_process(COMMAND "${OUT}/tide-cs${CMAKE_EXECUTABLE_SUFFIX}" --tests "${folder}" --tidec "${TIDEC}"
        RESULT_VARIABLE passed)
    if(NOT passed EQUAL 0)
        message(FATAL_ERROR "the C# front end's tests in ${folder} failed")
    endif()
endforeach()
