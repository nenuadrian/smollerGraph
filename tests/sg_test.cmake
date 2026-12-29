# Runs sg as a person would, and checks the code it exits with, and what it
# prints, its errors included, against a regular expression, in which a dot
# matches a newline too:
#
#   cmake -DEXPECT=<regex> [-DFAILS=ON] [-DINPUT=<file>] -P tests/sg_test.cmake -- <sg> <arguments>
#
# sg should exit with 0, or with 1 when the test says it FAILS.

# The command is what comes after the --.
set(command)
set(found OFF)
math(EXPR last "${CMAKE_ARGC} - 1")
foreach(i RANGE ${last})
  if(found)
    list(APPEND command "${CMAKE_ARGV${i}}")
  elseif("${CMAKE_ARGV${i}}" STREQUAL "--")
    set(found ON)
  endif()
endforeach()

set(input)
if(INPUT)
  set(input INPUT_FILE "${INPUT}")
endif()

# Naming one variable for both keeps what sg prints and its errors in the
# order they came.
execute_process(COMMAND ${command}
                ${input}
                ENCODING UTF-8
                RESULT_VARIABLE code
                OUTPUT_VARIABLE output
                ERROR_VARIABLE output)
# Windows ends lines with a carriage return too, and a test's expression ends
# them with one character, any character, as a newline can't be passed in it.
string(REPLACE "\r\n" "\n" output "${output}")
if(FAILS)
  set(expected 1)
else()
  set(expected 0)
endif()
if(NOT code STREQUAL expected)
  message(FATAL_ERROR "sg exited with ${code}, not ${expected}:\n${output}")
endif()
if(NOT output MATCHES "${EXPECT}")
  message(FATAL_ERROR "sg printed:\n${output}\nand not:\n${EXPECT}")
endif()
