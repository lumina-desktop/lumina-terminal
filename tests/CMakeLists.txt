# Each test file gives one executable. CMake registers each executable with CTest.
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)

set(TEST_NAMES
	CoreInfoTest
	VTermEngineTest
	PtyTest
	SessionInfoTest
	TerminalWidgetTest
	SettingsTest
	WindowTest
	SessionRestoreTest
	FeaturesTest
)

foreach(test_name ${TEST_NAMES})
    add_executable(${test_name} ${test_name}.cpp)
    target_link_libraries(${test_name} PRIVATE lumina-terminal-app ${QT}::Test)
    # The tests use the shell integration scripts in the source tree.
    target_compile_definitions(${test_name} PRIVATE LUMINA_TERMINAL_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
    add_test(NAME ${test_name} COMMAND ${test_name})
    # The tests do not use a display.
    set_tests_properties(${test_name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endforeach()
