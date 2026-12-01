# The C# front end's declarations of Tide's built-ins (notes/csharp-front-end.md, The generated API) are what
# `tidec --csharp-api` writes: a built-in added, changed or removed changes them, and the checked-in file must follow.
get_filename_component(dir "${OUT}" DIRECTORY)
file(MAKE_DIRECTORY "${dir}")
execute_process(COMMAND "${TIDEC}" --csharp-api "${OUT}" RESULT_VARIABLE result ERROR_VARIABLE diagnostics)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "tidec --csharp-api failed: ${diagnostics}")
endif()
file(READ "${OUT}" written)
file(READ "${CHECKED_IN}" checked_in)
string(REPLACE "\r\n" "\n" checked_in "${checked_in}") # A checkout with Windows' line endings
if(NOT written STREQUAL checked_in)
    message(FATAL_ERROR "${CHECKED_IN} is stale: tidec's built-ins have changed since it was written. Build tidec and "
                        "write it again, `tidec --csharp-api ${CHECKED_IN}`, then commit it (what changed: compare it "
                        "with ${OUT})")
endif()
