find_package(Qt6 REQUIRED COMPONENTS Test)

if(NOT UNI_BUILD_WINDOW)
  message(FATAL_ERROR "UNI_BUILD_TESTS needs UNI_BUILD_WINDOW=ON")
endif()

add_executable(uniwindow_tests test_core.cpp)
target_include_directories(uniwindow_tests PRIVATE ${PROJECT_SOURCE_DIR}/src/window)
target_link_libraries(uniwindow_tests PRIVATE uniwindow::window Qt6::Test)
add_test(NAME uniwindow_tests COMMAND uniwindow_tests)
set_tests_properties(uniwindow_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
