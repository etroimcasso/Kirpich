# Test runner. Auto-discovers any *.cpp in tests/
# so that adding a test file requires no CMake change.

file(GLOB TEST_SOURCES CONFIGURE_DEPENDS "*.cpp")

if(TEST_SOURCES)
    if(ANDROID)
        # On Android the suite is a program packaged as its own APK, com.kirpich.tests, and run on the
        # connected device or emulator. Its main (android/main.cpp) unpacks the files the cases read
        # from the checkout - tests/fixtures, the routines' sources in src/vm and the window icon in
        # app-icon/linux - out of the APK's assets into the app's data directory, which
        # KIRPICH_PROJECT_ROOT names here, and points HOME at the app's data directory, where a run
        # places the ROM at ci-assets/kirpich/tetris.gb.
        retropp_add_program(kirpich-tests PACKAGE com.kirpich.tests LABEL "Kirpich tests"
                            SOURCES ${TEST_SOURCES} android/main.cpp)
        target_compile_definitions(kirpich-tests PRIVATE
            KIRPICH_PROJECT_ROOT="/data/data/com.kirpich.tests/unpacked")
        set(_kirpich_test_assets "${CMAKE_BINARY_DIR}/android/kirpich-tests/assets")
        add_custom_command(TARGET kirpich-tests POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
                    "${CMAKE_SOURCE_DIR}/tests/fixtures" "${_kirpich_test_assets}/tests/fixtures"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
                    "${CMAKE_SOURCE_DIR}/src/vm" "${_kirpich_test_assets}/src/vm"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
                    "${CMAKE_SOURCE_DIR}/app-icon/linux" "${_kirpich_test_assets}/app-icon/linux"
            COMMENT "Copying the files the cases read into kirpich-tests' APK assets"
            VERBATIM)
        target_link_libraries(kirpich-tests PRIVATE
            kirpich-lib
            GTest::gtest
        )
    else()
        add_executable(kirpich-tests ${TEST_SOURCES})
        # Linked exactly as the shipped binary links it (src/CMakeLists.txt). A suite linked differently
        # from the program cannot catch a linkage defect in the program.
        target_link_libraries(kirpich-tests PRIVATE
            kirpich-lib
            GTest::gtest_main
        )
    endif()
    target_compile_features(kirpich-tests PRIVATE cxx_std_20)
    include(GoogleTest)
    if(ANDROID)
        # Discovery runs the test binary on the build machine, which an Android build cannot, so the suite
        # is one row that installs the APK on the connected device or emulator and runs every case there;
        # gtest's own report of the cases is in build/android/logs/kirpich-tests.Sweep.log.
        retropp_add_program_test(NAME kirpich-tests.Sweep TARGET kirpich-tests)
    else()
        gtest_discover_tests(kirpich-tests)
    endif()
endif()
