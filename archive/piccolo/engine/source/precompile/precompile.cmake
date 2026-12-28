# Run the host compiler as a tool. No Clang headers or libraries are needed.
get_filename_component(compiler_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
find_program(PICCOLO_CLANGXX NAMES clang++ HINTS "${compiler_dir}"
             "$ENV{ProgramFiles}/LLVM/bin" "$ENV{VCINSTALLDIR}/Tools/Llvm/x64/bin" REQUIRED)

set(parser_dir "${CMAKE_CURRENT_BINARY_DIR}/precompile")
set(parser_input "${parser_dir}/parser_header.h")
set(dump_script "${CMAKE_CURRENT_LIST_DIR}/dump_ast.cmake")
file(GLOB templates CONFIGURE_DEPENDS "${ENGINE_ROOT_DIR}/template/*.mustache")

# Only include reflection entry points. Other headers may already include
# generated serializers. Rescan when a header gains or loses a declaration.
set(generated "${ENGINE_ROOT_DIR}/source/_generated")
set(outputs "${generated}/reflection/all_reflection.h"
            "${generated}/serializer/all_serializer.h"
            "${generated}/serializer/all_serializer.ipp")
set(input "")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${PICCOLO_RUNTIME_HEADS} ${PICCOLO_EDITOR_HEADS})
foreach(header IN LISTS PICCOLO_RUNTIME_HEADS PICCOLO_EDITOR_HEADS)
    file(READ "${header}" source)
    if(source MATCHES "(^|[\n;{}])[ \t\r\n]*(CLASS|STRUCT)[ \t\r\n]*\\(")
        string(APPEND input "#include \"${header}\"\n")
        get_filename_component(stem "${header}" NAME_WLE)
        list(APPEND outputs "${generated}/reflection/${stem}.reflection.gen.h"
                            "${generated}/serializer/${stem}.serializer.gen.h")
    endif()
endforeach()
file(CONFIGURE OUTPUT "${parser_input}" CONTENT "${input}" @ONLY)

# Clang records the transitive includes, so editing an unrelated header
# does not run the AST dump. Older generators need explicit dependencies.
if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.21 OR
   (CMAKE_VERSION VERSION_GREATER_EQUAL 3.20 AND CMAKE_GENERATOR MATCHES "Ninja|Makefiles"))
    cmake_policy(SET CMP0116 NEW)
    set(header_dependencies DEPFILE "${parser_dir}/reflection.d")
else()
    set(header_dependencies DEPENDS ${PICCOLO_RUNTIME_HEADS} ${PICCOLO_EDITOR_HEADS})
endif()

add_custom_command(
    OUTPUT "${parser_dir}/reflection.stamp"
    BYPRODUCTS ${outputs}
    COMMAND "${CMAKE_COMMAND}" "-DCLANG=${PICCOLO_CLANGXX}" "-DWORK=${parser_dir}"
            "-DINCLUDES=$<TARGET_PROPERTY:PiccoloRuntime,INCLUDE_DIRECTORIES>"
            -P "${dump_script}"
    COMMAND PiccoloParser "${parser_dir}/ast.json" "${ENGINE_ROOT_DIR}/source"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${parser_dir}/ast.json"
    COMMAND "${CMAKE_COMMAND}" -E touch "${parser_dir}/reflection.stamp"
    DEPENDS PiccoloParser "${PICCOLO_CLANGXX}" "${dump_script}" "${parser_input}" ${templates}
    ${header_dependencies}
    COMMENT "Generating reflection and serialization code"
    VERBATIM)
add_custom_target(PiccoloPreCompile ALL DEPENDS "${parser_dir}/reflection.stamp")
