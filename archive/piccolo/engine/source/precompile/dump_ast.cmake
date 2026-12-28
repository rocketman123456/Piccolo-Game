cmake_minimum_required(VERSION 3.19)

list(FILTER INCLUDES EXCLUDE REGEX "^$")
list(REMOVE_DUPLICATES INCLUDES)
list(TRANSFORM INCLUDES PREPEND "-I")
execute_process(
    COMMAND "${CLANG}" -x c++ -std=c++17 -D__REFLECTION_PARSER__ -DNDEBUG -fsyntax-only
            -Xclang -ast-dump=json -Xclang -ast-dump-filter=Piccolo
            -MMD -MF "${WORK}/reflection.d" -MQ "${WORK}/reflection.stamp"
            ${INCLUDES} "${WORK}/parser_header.h"
    OUTPUT_FILE "${WORK}/ast.json"
    COMMAND_ERROR_IS_FATAL ANY)
