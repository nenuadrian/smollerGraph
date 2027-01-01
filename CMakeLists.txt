cmake_minimum_required(VERSION 3.28)
project(smollergraph VERSION 0.24.0 LANGUAGES CXX)

# Built alone, smollerGraph is the whole project, and it picks the build
# type and the standard. Fetched by another project, those are that project's
# to pick.
if(PROJECT_IS_TOP_LEVEL)
  # Without a build type, CMake builds without optimizations, which is no way
  # to measure a database, so an optimized build is the default.
  if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
  endif()
  set(CMAKE_CXX_STANDARD 20)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_CXX_EXTENSIONS OFF)
  set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
  # MSVC's programs need Microsoft's C++ runtime installed, unless they carry
  # a copy of it, as sg does. Abseil picks the installed one unless
  # it's told otherwise, and the two can't be linked together.
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  set(ABSL_MSVC_STATIC_RUNTIME ON)
endif()
# With Clang, CMake looks for C++20 modules, which we don't use.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

include(FetchContent)
# Abseil, Google's C++ library, for absl::Status and its string functions.
set(ABSL_PROPAGATE_CXX_STD ON)
FetchContent_Declare(
  abseil
  URL https://github.com/abseil/abseil-cpp/archive/refs/tags/20250512.1.tar.gz
  SYSTEM
  EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(abseil)

# GCC and Clang take the same warning flags, and MSVC has others. /utf-8
# reads our sources as UTF-8, as they're written, where MSVC would read them in
# the system's code page.
if(MSVC)
  add_compile_options(/W4 /utf-8)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(smollergraph src/graph.cc src/facts.cc src/query.cc src/pager.cc
                         src/api.cc src/buffer_pool.cc src/name_index.cc
                         src/lexer.cc src/parser.cc src/plan.cc
                         src/token_store.cc src/embed.cc
                         src/export.cc src/check.cc)
# The name another project links: CMake knows a name with :: in it is a
# target, and says so when it's missing, where it would take a plain name it
# can't find for a library file to look for.
add_library(smollergraph::smollergraph ALIAS smollergraph)
# The headers are in include/smollergraph, so another project includes them as
# "smollergraph/graph.h", and our names, such as graph.h, can't clash with its
# names.
target_include_directories(smollergraph PUBLIC include)
target_link_libraries(smollergraph PUBLIC absl::status absl::statusor
                      absl::strings)
# C++20 at least, for the library and for whatever links it, which can ask for
# a newer standard.
target_compile_features(smollergraph PUBLIC cxx_std_20)

# sg, which another project gets only when it asks for it, with
# SMOLLERGRAPH_SG, as most want the library alone, and an app for a phone
# would download cpp-httplib for a server it never builds. Even then, it's
# built when that project names it, as in cmake --build build --target sg. A
# browser runs no server, so the browser build has none.
option(SMOLLERGRAPH_SG
       "Add sg, with cpp-httplib for sg serve, to a project that fetches smollerGraph"
       OFF)
if((PROJECT_IS_TOP_LEVEL OR SMOLLERGRAPH_SG) AND NOT EMSCRIPTEN)
  # sg serve answers HTTP with cpp-httplib, a library in one header, without
  # HTTPS or compression, and without its install rules, which would put
  # its header in sg's download.
  set(HTTPLIB_INSTALL OFF)
  set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF)
  set(HTTPLIB_USE_ZLIB_IF_AVAILABLE OFF)
  set(HTTPLIB_USE_BROTLI_IF_AVAILABLE OFF)
  set(HTTPLIB_USE_ZSTD_IF_AVAILABLE OFF)
  FetchContent_Declare(
    httplib
    URL https://github.com/yhirose/cpp-httplib/archive/refs/tags/v0.60.1.tar.gz
  )
  FetchContent_MakeAvailable(httplib)
  add_executable(sg src/main.cc src/server.cc)
  target_link_libraries(sg PRIVATE smollergraph httplib::httplib)
  # On Windows, sg's manifest asks for UTF-8, which our names are written in,
  # for its arguments.
  if(MINGW)
    # MinGW's linker needs the manifest compiled as a resource.
    enable_language(RC)
    target_sources(sg PRIVATE src/sg.rc)
  elseif(WIN32)
    target_sources(sg PRIVATE src/sg.manifest)
  endif()
  # On Linux, sg carries a copy of the C++ standard library, as RHEL 9 has GCC 11's,
  # older than the one sg is built with.
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND PROJECT_IS_TOP_LEVEL)
    target_link_options(sg PRIVATE -static-libstdc++ -static-libgcc)
  endif()
  target_compile_definitions(sg PRIVATE
                             SMOLLERGRAPH_UI="${PROJECT_SOURCE_DIR}/ui")
  if(NOT PROJECT_IS_TOP_LEVEL)
    set_target_properties(sg PROPERTIES EXCLUDE_FROM_ALL ON)
  endif()
endif()

# The rest is for working on smollerGraph: the browser build, the
# tests, the tools and the docs.
if(NOT PROJECT_IS_TOP_LEVEL)
  return()
endif()
enable_testing()

# In a browser, built with emcmake: the library as WebAssembly, and the page's
# way into it, sg.js, with the facts it builds its graph from, in
# build-web/explorer, beside the UI's page, which runs there alone. A
# browser runs no server, and the tests here are GoogleTest's, so neither is
# built; the module's test runs it in Node, as a page would load it.
if(EMSCRIPTEN)
  add_executable(sg_web src/web.cc)
  set_target_properties(sg_web PROPERTIES
    OUTPUT_NAME sg
    RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/explorer)
  target_link_libraries(sg_web PRIVATE smollergraph)
  target_link_options(sg_web PRIVATE
    -lembind -sMODULARIZE -sEXPORT_ES6 -sALLOW_MEMORY_GROWTH
    "SHELL:--preload-file ${PROJECT_SOURCE_DIR}/examples/data/wikidata.txt@/wikidata.txt"
    "SHELL:--preload-file ${PROJECT_SOURCE_DIR}/examples/data/company.txt@/company.txt")
  # The page's files, without the benchmark's, which needs sg serve. CMake
  # copies them again whenever one changes, where a step after the build would
  # only run when sg.wasm is linked again.
  foreach(file index.html page.css app.js view.js api.js)
    configure_file(ui/${file} ${PROJECT_BINARY_DIR}/explorer/${file} COPYONLY)
  endforeach()
  # Emscripten's loader reads sg.data from the folder it runs in, so the test
  # runs in the module's.
  add_test(NAME web COMMAND node ${PROJECT_SOURCE_DIR}/tests/web_test.mjs
                            $<TARGET_FILE:sg_web>
           WORKING_DIRECTORY $<TARGET_FILE_DIR:sg_web>)
  # The explorer's download, its folder in a zip for any web server to serve:
  # cpack --config build-web/CPackConfig.cmake.
  install(DIRECTORY ${PROJECT_BINARY_DIR}/explorer/ DESTINATION .)
  set(CPACK_SYSTEM_NAME web)
  set(CPACK_GENERATOR ZIP)
  include(CPack)
  return()
endif()

# What a download of sg holds, which cmake --install puts in a folder and
# CPack packs in an archive, as cpack --config build/CPackConfig.cmake does:
# sg, the UI's page in a folder beside it, the facts to load, the README and
# the licence.
install(TARGETS sg RUNTIME DESTINATION .)
install(DIRECTORY ui/ DESTINATION ui)
install(DIRECTORY examples/data/ DESTINATION data)
install(FILES README.md LICENSE DESTINATION .)
# Each archive's name ends with the system and the processor it's for, as in
# smollergraph-0.21.0-linux-x86_64.tar.gz, unless it's given another.
if(NOT CPACK_SYSTEM_NAME)
  if(APPLE)
    set(CPACK_SYSTEM_NAME macos-${CMAKE_SYSTEM_PROCESSOR})
  else()
    string(TOLOWER "${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}"
           CPACK_SYSTEM_NAME)
  endif()
endif()
# A tar.gz for Linux, and a zip for Windows and macOS, which open one with a
# double-click.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set(CPACK_GENERATOR TGZ)
else()
  set(CPACK_GENERATOR ZIP)
endif()
include(CPack)

FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.tar.gz
  EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(googletest)
add_executable(smollergraph_tests tests/graph_test.cc tests/pager_test.cc
                                  tests/record_file_test.cc tests/api_test.cc
                                  tests/buffer_pool_test.cc
                                  tests/name_index_test.cc tests/lexer_test.cc
                                  tests/parser_test.cc tests/plan_test.cc
                                  tests/token_store_test.cc
                                  tests/path_test.cc tests/embed_test.cc
                                  tests/export_test.cc tests/check_test.cc
                                  tests/server_test.cc
                                  src/server.cc)
target_link_libraries(smollergraph_tests PRIVATE smollergraph httplib::httplib
                      GTest::gtest_main)
# The server's tests serve the UI's page from the source tree.
target_compile_definitions(smollergraph_tests PRIVATE
                           SMOLLERGRAPH_UI="${PROJECT_SOURCE_DIR}/ui")

include(GoogleTest)
gtest_discover_tests(smollergraph_tests)

# sg's tests run it as a person would, through tests/sg_test.cmake, which
# checks what it prints against a regular expression, and whether it worked.
# sg.load loads the animals into a graph in the build folder, and the tests
# after it read it, so they take turns. sg.clean deletes what they write
# first.
set(sg_graph ${PROJECT_BINARY_DIR}/sg_test.sg)
set(sg_export ${PROJECT_BINARY_DIR}/sg_test_export)
set(sg_missing ${PROJECT_BINARY_DIR}/sg_test_missing.sg)
add_test(NAME sg.clean
         COMMAND ${CMAKE_COMMAND} -E rm -rf ${sg_graph} ${sg_export}
                 ${sg_missing})
set_tests_properties(sg.clean PROPERTIES FIXTURES_SETUP sg_clean)
function(sg_test name expect)
  cmake_parse_arguments(PARSE_ARGV 2 arg "FAILS" "SETUP;NEEDS;INPUT" "RUN")
  if(NOT arg_NEEDS)
    set(arg_NEEDS sg_graph)
  endif()
  add_test(NAME sg.${name}
           COMMAND ${CMAKE_COMMAND} "-DEXPECT=${expect}" -DFAILS=${arg_FAILS}
                   "-DINPUT=${arg_INPUT}" -P ${PROJECT_SOURCE_DIR}/tests/sg_test.cmake
                   -- $<TARGET_FILE:sg> ${arg_RUN})
  set_tests_properties(sg.${name} PROPERTIES
    RESOURCE_LOCK sg_graph
    FIXTURES_SETUP "${arg_SETUP}"
    FIXTURES_REQUIRED "${arg_NEEDS}")
endfunction()

set(data ${PROJECT_SOURCE_DIR}/examples/data)
set(test_data ${PROJECT_SOURCE_DIR}/tests/data)
sg_test(load "^10 nodes, 15 relationships, in [0-9.]+ s" SETUP sg_graph
        NEEDS sg_clean RUN load ${sg_graph} ${data}/animals.txt)
sg_test(check "^ok: relationship chains and name index agree" RUN check ${sg_graph})
sg_test(check_missing "^sg: nodes: not a regular file" FAILS RUN check ${sg_missing})
sg_test(load_missing_file "^sg: can't open .*nowhere.txt" FAILS
        RUN load ${sg_graph} ${test_data}/nowhere.txt)
sg_test(load_broken_fact "^sg: line 1: expected '\\)': \\(Red fox\\)" FAILS
        RUN load ${sg_graph} ${test_data}/broken.txt)
sg_test(load_into_a_file "^sg: can't open the graph in .*nodes: can't make" FAILS
        RUN load ${sg_graph}/nodes ${data}/animals.txt)
sg_test(walk "^Clover.Wheat.$" RUN walk ${sg_graph} "Red fox" EATS 2)
sg_test(walk_hops "^sg: hops must be a whole number, not -1" FAILS
        RUN walk ${sg_graph} "Red fox" EATS -1)
sg_test(walk_no_node "^sg: there's no node called Unicorn" FAILS
        RUN walk ${sg_graph} Unicorn EATS 1)
sg_test(path "^\\(Tawny owl\\)-.*\\(Red fox\\)-.*\\(Rabbit\\).3 hops"
        RUN path ${sg_graph} "Tawny owl" Rabbit EATS)
sg_test(path_none "^No path, " RUN path ${sg_graph} Clover Meadow EATS)
sg_test(query "^a.name . b.name.Rabbit . Clover.Field mouse . Wheat.2 rows"
        RUN query ${sg_graph}
            "MATCH (a:Animal)-[:EATS]->(b:Plant) RETURN a.name, b.name")
# A bad query between the two good ones leaves the shell and its cached pages intact.
set(shell_rows "a.name . b.name.Rabbit . Clover.Field mouse . Wheat.2 rows in [0-9.]+ ms, ")
sg_test(shell "^${shell_rows}[1-9][0-9]* pages? read.sg: expected \\) at 9, not RETURN.${shell_rows}0 pages read.$"
        FAILS INPUT ${test_data}/queries.txt RUN shell ${sg_graph})
sg_test(query_order "^a.name . a.weight_g.Field mouse . 25.Tawny owl . 500.2 rows"
        RUN query ${sg_graph}
            "MATCH (a:Animal) RETURN a.name, a.weight_g ORDER BY a.weight_g LIMIT 2")
sg_test(query_order_path "^b.name . length\\(p\\).Clover . 4.1 row"
        RUN query ${sg_graph}
            "MATCH p = shortestPath((a {name: 'Tawny owl'})-[:EATS*]-(b:Plant)) RETURN b.name, length(p) ORDER BY length(p) DESC LIMIT 1")
sg_test(query_count "^b.name . count\\(a\\).Field mouse . 2.Clover . 1.2 rows"
        RUN query ${sg_graph}
            "MATCH (a)-[:EATS]->(b) RETURN b.name, count(a) ORDER BY count(a) DESC, b.name LIMIT 2")
sg_test(query_count_empty "^count\\(\\*\\).0.1 row"
        RUN query ${sg_graph} "MATCH (a:Absent) RETURN count(*)")
sg_test(query_explain "^AllNodesScan \\(a\\).Expand"
        RUN query ${sg_graph} "EXPLAIN MATCH (a)-[:EATS]->(b) RETURN b.name")
sg_test(query_utf8 "Réunion Kestrel"
        RUN query ${sg_graph}
            "EXPLAIN MATCH (a {name: 'Réunion Kestrel'}) RETURN a.name")
sg_test(query_error "^sg: expected \\) at 9, not RETURN" FAILS
        RUN query ${sg_graph} "MATCH (a RETURN a.name")
sg_test(query_no_graph "^sg: there's no graph in .*sg_test_missing.sg" FAILS
        RUN query ${sg_missing} "MATCH (a) RETURN a.name")
sg_test(embed "^10 embeddings of 256 numbers" SETUP sg_embeddings
        RUN embed ${sg_graph} EATS)
sg_test(embed_again "^10 embeddings of 256 numbers" NEEDS sg_embeddings
        RUN embed ${sg_graph} EATS)
sg_test(similar "^[0-9.]+  Tawny owl \\(Animal\\).$" NEEDS sg_embeddings
        RUN similar ${sg_graph} "Field mouse" 1)
sg_test(similar_k "^sg: k is a number of nodes, not 0" FAILS
        RUN similar ${sg_graph} "Field mouse" 0)
sg_test(export "^10 nodes and 15 relationships, in"
        RUN export ${sg_graph} ${sg_export})
sg_test(export_file "^sg: can't make .*nodes" FAILS
        RUN export ${sg_graph} ${sg_graph}/nodes)
sg_test(bench "\"queries\": 2, \"results\": 3,"
        RUN bench ${sg_graph} ${test_data}/starts.txt
            "MATCH (a {name: $name})-[:EATS]->(b) RETURN b.name")
sg_test(serve_port "^sg: a port is a number from 1 to 65535, not 70000" FAILS
        RUN serve ${sg_graph} 70000)
sg_test(usage "^usage: sg load" FAILS)

# tools/csv_to_facts.py has its tests in Python, which run where CMake finds
# it, as the Dockerfile's toolchain has it.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  add_test(NAME tools.csv_to_facts
           COMMAND Python3::Interpreter
                   ${PROJECT_SOURCE_DIR}/tests/test_csv_to_facts.py)
endif()

# GDB's printers for our types, tools/gdb/smollergraph.py, are tested when
# CMake finds GDB, as the Dockerfile's debug stage has it. Each test runs sg
# under GDB, with the printers and a script from tests/gdb, through
# tests/sg_test.cmake, and checks what they print, so a field a printer reads
# that's renamed or moved fails a test, rather than a debugging session.
# MSVC writes PDB files, which GDB doesn't read, and GitHub's Windows runner
# has GDB on its path.
find_program(GDB_EXECUTABLE gdb)
if(GDB_EXECUTABLE AND NOT MSVC AND CMAKE_BUILD_TYPE STREQUAL "Debug")
  function(gdb_test name expect)
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "SUFFIX" "RUN")
    add_test(NAME gdb.${name}${arg_SUFFIX}
             COMMAND ${CMAKE_COMMAND} "-DEXPECT=${expect}"
                     -P ${PROJECT_SOURCE_DIR}/tests/sg_test.cmake
                     -- ${GDB_EXECUTABLE} -batch -nx
                     -ex "source ${PROJECT_SOURCE_DIR}/tools/gdb/smollergraph.py"
                     -x ${PROJECT_SOURCE_DIR}/tests/gdb/${name}.gdb
                     --args $<TARGET_FILE:sg> ${arg_RUN})
    set_tests_properties(gdb.${name}${arg_SUFFIX} PROPERTIES
      RESOURCE_LOCK sg_graph
      FIXTURES_REQUIRED sg_graph)
  endfunction()

  # Where the parser gives up, the token it stopped at, then all of them.
  string(CONCAT expect "\\$1 = word RETURN at 9."
         "\\$2 = std::vector of length 8, capacity [0-9]+ = "
         "{word MATCH at 0, symbol \\( at 6, word a at 7, "
         "word RETURN at 9, word a at 16, symbol \\. at 17, word name at 18, "
         "end at 22}")
  gdb_test(parser "${expect}" RUN query ${sg_graph} "MATCH (a RETURN a.name")
  # A plan, as EXPLAIN shows it in sg.query_explain, and a step alone.
  string(CONCAT plan "\\$1 = NodeIndexSeek \\(b {name: 'Field mouse'}\\)."
         "Expand \\(b\\)<-\\[:EATS\\]-\\(a\\).Filter a:Animal.Return a\\.name")
  set(step "\\$2 = Expand \\(_0\\)<-\\[:EATS\\]-\\(_1\\)")
  set(query "MATCH (a:Animal)-[:EATS]->(b {name: 'Field mouse'}) RETURN a.name")
  gdb_test(plan "${plan}.${step}" RUN query ${sg_graph} "${query}")
  foreach(limit IN ITEMS 0 2)
    gdb_test(plan "${plan}.Limit ${limit}.${step}" SUFFIX "_limit_${limit}"
             RUN query ${sg_graph} "${query} LIMIT ${limit}")
  endforeach()
  set(query "MATCH (a:Animal) RETURN a.name, a.weight_g ORDER BY a.weight_g DESC, a.name")
  set(order "Return a\\.name, a\\.weight_g.Sort a\\.weight_g DESC, a\\.name ASC")
  gdb_test(order_plan "${order}" RUN query ${sg_graph} "${query}")
  foreach(limit IN ITEMS 0 2)
    gdb_test(order_plan "${order}.Limit ${limit}" SUFFIX "_limit_${limit}"
             RUN query ${sg_graph} "${query} LIMIT ${limit}")
  endforeach()
  gdb_test(order_plan "Return b\\.name, length\\(p\\).Sort length\\(p\\) DESC.Limit 1"
           SUFFIX "_path_function" RUN query ${sg_graph}
               "MATCH p = shortestPath((a {name: 'Tawny owl'})-[:EATS*]-(b:Plant)) RETURN b.name, length(p) ORDER BY length(p) DESC LIMIT 1")
  gdb_test(order_plan "EagerAggregation.Return b\\.name, count\\(a\\).Sort count\\(a\\) DESC.Limit 2"
           SUFFIX "_aggregate" RUN query ${sg_graph}
               "MATCH (a)-[:EATS]->(b) RETURN b.name, count(a) ORDER BY count(a) DESC LIMIT 2")
  # The graph, the field mouse's record, two of its properties, a string and
  # a whole number, its newest relationship out, and the nodes' frames.
  string(CONCAT expect "\\$1 = 10 nodes, 15 relationships, 13 properties."
         "\\$2 = \\(Field mouse\\) label 0, first_out 14, first_in 12, "
         "first_property 8.\\$3 = diet: 'omnivore', next 7."
         "\\$4 = legs: 4, next 6."
         "\\$5 = \\(2\\)-\\[type 3\\]->\\(5\\), next_out 7, next_in none, "
         "first_property none."
         "\\$6 = std::vector of length 2, capacity 16384 = "
         "{page 0, 0 pins, clean, referenced, "
         "page 1, 0 pins, clean, referenced}")
  set(query "MATCH (a)-[:EATS]->(b) WHERE b.weight_g < 1000 RETURN b.name")
  gdb_test(records "${expect}" RUN query ${sg_graph} "${query}")
endif()

add_executable(make_friends tools/make_friends.cc)

