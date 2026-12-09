# Copyright (c) 2026 Andrea Ballestrazzi
# SPDX-License-Identifier: MIT

include(CTest)
include(Catch)

set(ASTALI_CORE_TESTS_TARGET astali-core-tests)

set(ASTALI_CORE_TESTS_SOURCE_FILES
  placeholder.tests.cpp
)

add_executable(${ASTALI_CORE_TESTS_TARGET} ${ASTALI_CORE_TESTS_SOURCE_FILES})
target_link_libraries(${ASTALI_CORE_TESTS_TARGET}
  PRIVATE
  astali-core
  astali-warnings
  Catch2::Catch2WithMain
)

catch_discover_tests(${ASTALI_CORE_TESTS_TARGET}
  WORKING_DIRECTORY $<TARGET_FILE_DIR:astali-core-tests>
)
