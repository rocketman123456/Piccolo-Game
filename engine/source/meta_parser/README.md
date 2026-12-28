## Reflection generation

> 原版工具资料。下文路径相对[归档工程根目录](../../../archive/piccolo/)。

`PiccoloPreCompile` runs the host `clang++` in C++17 syntax-only mode on headers
containing `CLASS` or `STRUCT`. The compiler writes a filtered JSON AST to the
build directory. `PiccoloParser` reads that file with the project's static
`json11` library and renders the Mustache templates into `engine/source/_generated`.
The AST is removed after a successful run. The parser executable stays in
`<build>/engine/source/meta_parser/` (under the configuration name for multi-config builds).

The compiler needs to expose extra `annotate` arguments as string literals in its
JSON AST. To select a different host compiler, configure CMake with
`-DPICCOLO_CLANGXX=/path/to/clang++`. This can be separate from the engine compiler.
No libclang package or LLVM source checkout is required.

Use a unique header basename for each group of reflected types. CMake tracks the
headers, templates and parser. Unchanged generated files keep their timestamps.
To build just the generator and check the reflection pipeline, run from the project root.

```sh
cmake -S . -B build -DPICCOLO_BUILD_TESTS=ON
cmake --build build --target PiccoloPreCompile --config Debug
cmake -E chdir build ctest -C Debug -R '^MetaParserSmoke$' --output-on-failure
```

## Copyright Notice

Part of the codes in `engine/source/metaParser/Parser` is derived from [CPP-Reflection](https://github.com/AustinBrunkHorst/CPP-Reflection) Copyright (c) 2016 Austin BrunkHorst
