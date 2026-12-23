# Check the actual stderr of both clients, including spaces before the caret.
function(check_error source expected)
    if(EXISTS diagnostic-input.txt)
        message(FATAL_ERROR "Refusing to overwrite diagnostic-input.txt")
    endif()
    file(WRITE diagnostic-input.txt "${source}")
    execute_process(COMMAND ${ARGN} INPUT_FILE diagnostic-input.txt
                    RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
    file(REMOVE diagnostic-input.txt)
    if(NOT status STREQUAL "1" OR NOT out STREQUAL "" OR NOT err STREQUAL expected)
        message(FATAL_ERROR "${ARGN} exited ${status}\nstdout: ${out}\nexpected:\n${expected}actual:\n${err}")
    endif()
endfunction()

check_error("int x;\r\n\t08\r\n" "-:2: \t08\n     \t ^ invalid octal digit\n"
            "${MINIC}" --dump-tokens -)
check_error("int x" "-:1: int x\n          ^ Expect ';' after declaration.\n"
            "${MINIC}" --dump-ast -)
check_error("int main(){\n  return bad;\n}" "-:2:   return bad;\n              ^ undefined variable 'bad'\n"
            "${MINIC}" --check -)
check_error("int main(){\n  return bad();\n}" "-:2:   return bad();\n              ^ undefined function 'bad'\n"
            "${MINIC}" --check -)
check_error("void f(){\n  break;\n}" "-:2:   break;\n       ^ break outside loop\n"
            "${MINIC}" --check -)
check_error("int a[2][2]={1,\n  {2}};" "-:2:   {2}};\n       ^ misaligned array initializer\n"
            "${MINIC}" --dump-typed-ast -)
check_error("int n=1/0;" "-:1: int n=1/0;\n            ^ division by zero in constant expression\n"
            "${MINIC}" --check -)
check_error("===\nint a /* =a */;\nint b;\n---\nbindings\n"
            "diagnostic-input.txt:3: int b;\n                            ^ actual: expected /* =label */ or /* @label */\nexpected: bindings\n"
            "${BINDINGS}" diagnostic-input.txt)
