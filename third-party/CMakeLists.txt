# Copyright (c) 2026 Andrea Ballestrazzi

include(FetchContent)

# Fetch the engine from the public repo (github.com/WinterWind33/tca-engine)
FetchContent_Declare(
  tca-engine
  GIT_REPOSITORY https://github.com/WinterWind33/tca-engine.git
  GIT_TAG 69a1a7ad63d9ebb03b7282be48ca3b3f6a71d552 # Some commit after v0.24.0 for compilation and ci fixes
)

FetchContent_MakeAvailable(tca-engine)
