# Copyright (c) 2026 Andrea Ballestrazzi
# SPDX-License-Identifier: MIT

include(FetchContent)

# Fetch the engine from the public repo (github.com/WinterWind33/tca-engine)
FetchContent_Declare(
  tca-engine
  GIT_REPOSITORY https://github.com/WinterWind33/tca-engine.git
  GIT_TAG 69a1a7ad63d9ebb03b7282be48ca3b3f6a71d552 # Some commit after v0.24.0 for compilation and ci fixes
  SYSTEM # Suppress warnings for third-party libraries
)

set(TCA_ENGINE_CXX_STANDARD ${ASTALI_CXX_STANDARD})
set(TCA_ENGINE_BUILD_TESTS OFF)
set(TCA_ENGINE_BUILD_EXAMPLES OFF)
set(TCA_ENGINE_BUILD_TESTING_SUPPORT ${ASTALI_BUILD_TESTS})
set(TCA_ENGINE_BUILD_WEB_MODULE OFF)
set(TCA_ENGINE_BUILD_SETTINGS_MODULE OFF)
set(TCA_ENGINE_BIN_DIR ${ASTALI_BIN_ABS_FOLDER}/$<CONFIG>)
set(TCA_ENGINE_LIB_DIR ${ASTALI_LIB_ABS_FOLDER}/$<CONFIG>)

FetchContent_MakeAvailable(tca-engine)
