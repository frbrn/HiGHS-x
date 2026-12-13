# CMakeLists.txt for highspy wheel
# Builds python bindings for HiGHS library
#
# We use static linking for easier distribution, but using a shared library can simplify 
# debugging and development, i.e., can simply update libhighs without rebuilding the wheel. 
# NOTE: HiGHS library can statically link to highs_extras if built with BUILD_SHARED_EXTRAS_LIB=OFF
cmake_minimum_required(VERSION 3.15...3.27)

project(_core LANGUAGES CXX)

# Find Python 3
find_package(Python COMPONENTS Interpreter Development.Module REQUIRED)
find_package(pybind11 CONFIG)

# libhighs is configured before this directory is added, so whether it is linked
# statically is decided by BUILD_SHARED_LIBS in the top-level CMakeLists.txt
set(BUILD_SHARED_EXTRAS_LIB ON)
set(BUILD_CXX ON)
set(BUILD_TESTING OFF)
set(BUILD_SAMPLES OFF)
set(BUILD_EXAMPLES OFF)
set(BUILD_CXX_EXE OFF)

# build highs library with output into build/highs directory
# add_subdirectory(
#     "${CMAKE_CURRENT_LIST_DIR}/../"
#     "${CMAKE_CURRENT_BINARY_DIR}/highs")

python_add_library(_core MODULE highs_bindings.cpp WITH_SOABI)
target_link_libraries(_core PRIVATE pybind11::headers highs ${CMAKE_DL_LIBS})

if (APPLE)
  set_target_properties(_core PROPERTIES INSTALL_RPATH "@loader_path")
else()
  set_target_properties(_core PROPERTIES INSTALL_RPATH "$ORIGIN")
endif()

set_target_properties(_core PROPERTIES
    BUILD_WITH_INSTALL_RPATH TRUE
)

# A source archive can supply the revision explicitly. A checkout must match it.
set(x_commit "$ENV{HIGHS_X_COMMIT}")
if(EXISTS "${CMAKE_SOURCE_DIR}/.git")
  execute_process(COMMAND git rev-parse HEAD
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}" OUTPUT_VARIABLE checkout_commit
    OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE git_result)
  if(NOT git_result EQUAL 0 OR (x_commit AND NOT x_commit STREQUAL checkout_commit))
    message(FATAL_ERROR "Cannot verify HiGHS-x source commit")
  endif()
  set(x_commit "${checkout_commit}")
  execute_process(COMMAND git rev-parse --absolute-git-dir
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}" OUTPUT_VARIABLE x_git_dir
    OUTPUT_STRIP_TRAILING_WHITESPACE)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${x_git_dir}/HEAD")
endif()
string(LENGTH "${x_commit}" x_len)
if(NOT x_len EQUAL 40 OR NOT x_commit MATCHES "^[0-9a-f]+$")
  message(FATAL_ERROR "Provide the full source commit via HIGHS_X_COMMIT")
endif()
file(STRINGS "${CMAKE_SOURCE_DIR}/pyproject.toml" x_line REGEX "^version = ")
string(REGEX MATCH "[0-9]+[.][0-9]+[.][0-9]+[.]post[0-9]+" x_version "${x_line}")
if(NOT x_version OR (SKBUILD_PROJECT_VERSION_FULL AND NOT SKBUILD_PROJECT_VERSION_FULL STREQUAL x_version))
  message(FATAL_ERROR "HiGHS-x package version is missing or inconsistent")
endif()
target_compile_definitions(_core PRIVATE VERSION_INFO=${PROJECT_VERSION}
  HIGHS_X_VERSION="${x_version}" HIGHS_X_COMMIT="${x_commit}")

install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/highspy/"
  DESTINATION highspy_x COMPONENT python FILES_MATCHING
  PATTERN "*.py" PATTERN "*.pyi" PATTERN "py.typed"
  PATTERN "__pycache__" EXCLUDE)


target_include_directories(_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/../highs>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/../extern>)

if(MSVC)
  target_compile_options(_core PRIVATE "/bigobj")
endif()

if (NOT MSVC)
  target_compile_options(_core PRIVATE "-ftemplate-depth=2048")
endif()

if(CUPDLP_GPU)
  target_link_libraries(_core PRIVATE cudalin ${CUDA_LIBRARY})
endif()

# The install directory is the output (wheel) directory
install(TARGETS _core
        RUNTIME DESTINATION highspy_x
        LIBRARY DESTINATION highspy_x
        COMPONENT python)

if (CUPDLP_GPU)
  # Use install(FILES) to avoid CMake 4.x cross-directory install(TARGETS)
  # restrictions (silently ignored for targets owned by other directories).
  if (WIN32)
    install(FILES $<TARGET_FILE:highs>
            DESTINATION highspy_x
            COMPONENT python)
  else()
    install(FILES $<TARGET_FILE:highs>
            DESTINATION highspy_x
            RENAME $<TARGET_SONAME_FILE_NAME:highs>
            COMPONENT python)
    # install(FILES) does not update RPATH (unlike install(TARGETS)).
    # Without this, the embedded build-tree RPATH prevents libhighs from
    # finding libcudalin at $ORIGIN after installation.
    install(CODE "
      file(RPATH_SET
        FILE \"\${CMAKE_INSTALL_PREFIX}/highspy_x/$<TARGET_SONAME_FILE_NAME:highs>\"
        NEW_RPATH \"\$ORIGIN\")
    " COMPONENT python)
  endif()
  if (NOT HIGHS_GPU_LIB)
    install(FILES $<TARGET_FILE:cudalin>
            DESTINATION highspy_x
            COMPONENT python)
  endif()
else()
  install(TARGETS highs
          RUNTIME DESTINATION highspy_x
          LIBRARY DESTINATION highspy_x
          NAMELINK_SKIP
          COMPONENT python)
endif()
