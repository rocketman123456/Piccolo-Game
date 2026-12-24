cmake_minimum_required(VERSION 3.19)

set(source "${WORK}/source")
set(reflection "${source}/_generated/reflection/fixture.reflection.gen.h")
set(serializer "${source}/_generated/serializer/all_serializer.ipp")
file(MAKE_DIRECTORY "${source}")
file(COPY "${ENGINE}/template" DESTINATION "${WORK}")
file(REMOVE "${reflection}" "${serializer}")
file(WRITE "${source}/fixture.h" [=[
#include "runtime/core/meta/reflection/reflection.h"
namespace Piccolo {
    STRUCT(Parent, Fields) {
        int m_id;
        META(Disable) int m_disabled;
#ifndef NDEBUG
        int m_debug;
#endif
    };
    CLASS(Child : public Parent, WhiteListFields, WhiteListMethods) {
    public:
        META(Enable) std::vector<int> m_values;
        int m_hidden;
        META(Enable) void reset();
        void hiddenMethod();
    };
}
]=])

file(WRITE "${WORK}/parser_header.h" "#include \"${source}/fixture.h\"\n")
set(INCLUDES "${ENGINE}/source" "${ENGINE}/3rdparty/json11")
include("${ENGINE}/source/precompile/dump_ast.cmake")
execute_process(COMMAND "${PARSER}" "${WORK}/ast.json" "${source}" COMMAND_ERROR_IS_FATAL ANY)
file(READ "${reflection}" fields)
file(READ "${serializer}" code)
foreach(expected IN ITEMS TypeParentOperator TypeChildOperator "TypeMetaDef(Parent,"
        getFieldName_m_id getFieldName_m_values "REGISTER_ARRAY_TO_MAP(\"std::vector<int>\"" getMethodName_reset)
    string(FIND "${fields}" "${expected}" position)
    if(position EQUAL -1)
        message(FATAL_ERROR "Missing reflection entry: ${expected}")
    endif()
endforeach()
if(NOT code MATCHES "instance[.]m_values" OR "${fields}${code}" MATCHES "m_disabled|m_hidden|m_debug|hiddenMethod")
    message(FATAL_ERROR "Incorrect field or method selection")
endif()

file(WRITE "${WORK}/broken.json" "{\"kind\":")
execute_process(COMMAND "${PARSER}" "${WORK}/broken.json" "${source}" RESULT_VARIABLE result)
file(READ "${reflection}" new_fields)
file(READ "${serializer}" new_code)
if(NOT result MATCHES "^[1-9][0-9]*$" OR NOT fields STREQUAL new_fields OR NOT code STREQUAL new_code)
    message(FATAL_ERROR "Malformed AST must fail without modifying generated files")
endif()
