# Builds tide-cs into OUT and runs every test folder of the C# front end with TIDEC.
execute_process(COMMAND "${DOTNET}" build "${SOURCE}/Cli" -c Release -o "${OUT}" --nologo -v q
    RESULT_VARIABLE built OUTPUT_VARIABLE said ERROR_VARIABLE said)
if(NOT built EQUAL 0)
    message(FATAL_ERROR "tide-cs didn't build:\n${said}")
endif()
# tests/: the spelling's own tests, and each folder of tests/examples/ (the docs' examples written in C#);
# tests/pending/ (examples waiting on a gap) isn't run
# Through dotnet rather than tide-cs's own launcher, which finds no runtime where dotnet isn't installed in its
# default place and DOTNET_ROOT isn't set (GitHub's macOS runners)
execute_process(COMMAND "${DOTNET}" "${OUT}/tide-cs.dll" --tests "${SOURCE}/tests" --tidec "${TIDEC}"
    RESULT_VARIABLE passed)
if(NOT passed EQUAL 0)
    message(FATAL_ERROR "the C# front end's tests failed")
endif()
