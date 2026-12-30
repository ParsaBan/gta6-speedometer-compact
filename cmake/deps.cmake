include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

FetchContent_Declare(minhook
  GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git
  GIT_TAG c3fcafdc10146beb5919319d0683e44e3c30d537)  # v1.3.4
FetchContent_Declare(googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG b514bdc898e2951020cbdca1304b75f5950d1f59)  # v1.15.2

set(INSTALL_GTEST OFF CACHE INTERNAL "")
FetchContent_MakeAvailable(minhook googletest)
