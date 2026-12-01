cmake_minimum_required(VERSION 3.16)

# This block applies only when CMake builds this directory as a separate project (a separate repository).
# It does not apply when the desktop tree includes this directory.
# The LibLumina package gives these items:
# - the target libLumina
# - the variables QT and QT_MIN_VERSION
# - the compiler settings
# - the install directories
# - the function lumina_add_manpage()
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(lumina-terminal VERSION 6.0.0 LANGUAGES CXX)
    find_package(LibLumina 6.0 REQUIRED)
    find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Core Gui Widgets)
    # This module gives the option BUILD_TESTING (the default is on) and makes "ctest" available.
    include(CTest)
endif()

# libvterm is the core of the terminal emulation (MIT license). Linux and FreeBSD supply vterm.pc.
find_package(PkgConfig REQUIRED)
pkg_check_modules(VTERM REQUIRED IMPORTED_TARGET vterm)

# ---------------------------------------------------------------------------
# The terminal core is a static library. It has no tabs, no windows and no settings files.
# Other programs (lumina-fm2, a drop-down host, a panel plugin) link this target.
# ---------------------------------------------------------------------------
# Each operating system has a different method to read the data of a process (user, directory, arguments).
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(PROCESS_INFO_SOURCE src/core/ProcessInfo_linux.cpp)
elseif(CMAKE_SYSTEM_NAME MATCHES "FreeBSD")
    set(PROCESS_INFO_SOURCE src/core/ProcessInfo_freebsd.cpp)
else()
    set(PROCESS_INFO_SOURCE src/core/ProcessInfo_other.cpp)
endif()

add_library(lumina-terminal-core STATIC
	src/core/CoreInfo.cpp
	src/core/GitBranch.cpp
	src/core/Pty.cpp
	src/core/ProcessInfo.cpp
	${PROCESS_INFO_SOURCE}
	src/core/SessionInfo.cpp
	src/core/VTermEngine.cpp
	src/core/TerminalWidget.cpp
	src/core/TerminalOptions.h
)

target_include_directories(lumina-terminal-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/core)

target_link_libraries(
    lumina-terminal-core
    PUBLIC ${QT}::Core ${QT}::Gui ${QT}::Widgets
    PRIVATE PkgConfig::VTERM
)

# On FreeBSD and on older Linux C libraries, forkpty() is in libutil.
# On newer Linux C libraries, forkpty() is in the C library.
# Then CMake finds no libutil and the link step does not need it.
find_library(UTIL_LIBRARY util)
if(UTIL_LIBRARY)
    target_link_libraries(lumina-terminal-core PRIVATE ${UTIL_LIBRARY})
endif()

# ---------------------------------------------------------------------------
# The session layer contains the settings. Later it also contains saved layouts, history and ssh targets.
# The session layer has no window classes.
# ---------------------------------------------------------------------------
add_library(lumina-terminal-session STATIC
	src/session/HistoryLogger.cpp
	src/session/HistorySearch.cpp
	src/session/LayoutModel.cpp
	src/session/SessionStore.cpp
	src/session/Settings.cpp
)

target_include_directories(lumina-terminal-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/session)

target_link_libraries(lumina-terminal-session PUBLIC lumina-terminal-core ${QT}::Core)

# ---------------------------------------------------------------------------
# The windows of the application. They are in a separate library to let the tests use them.
# ---------------------------------------------------------------------------
add_library(lumina-terminal-app STATIC
	src/app/ConfigDialog.cpp
	src/app/FindBar.cpp
	src/app/HistorySearchDialog.cpp
	src/app/MainWindow.cpp
	src/app/SessionManager.cpp
	src/app/TabBarStyle.cpp
	src/app/TabPage.cpp
	src/app/TerminalFactory.cpp
)

target_include_directories(lumina-terminal-app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/app)

target_link_libraries(lumina-terminal-app PUBLIC lumina-terminal-session lumina-terminal-core ${QT}::Widgets)

# These definitions tell the program where to find the shell integration scripts.
# The program uses the installed copy.
# If the program starts from its build directory, it uses the copy in the source tree.
target_compile_definitions(
    lumina-terminal-app
    PRIVATE
    LUMINA_TERMINAL_DATA_DIR="${CMAKE_INSTALL_FULL_DATADIR}/lumina-desktop/lumina-terminal"
    LUMINA_TERMINAL_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    LUMINA_TERMINAL_BUILD_DIR="${CMAKE_CURRENT_BINARY_DIR}"
)

# ---------------------------------------------------------------------------
# The application.
# ---------------------------------------------------------------------------
add_executable(lumina-terminal
	src/app/main.cpp
)

lumina_add_manpage(lumina-terminal lumina-terminal.1 1)

target_link_libraries(
    lumina-terminal
    PRIVATE lumina-terminal-app libLumina ${QT}::Core ${QT}::Gui ${QT}::Widgets
)

install(TARGETS lumina-terminal)
install(FILES lumina-terminal.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(DIRECTORY shell-integration DESTINATION ${CMAKE_INSTALL_DATADIR}/lumina-desktop/lumina-terminal)

# ---------------------------------------------------------------------------
# The tests use QtTest. Use "ctest --test-dir <build directory>" to do the tests.
# ---------------------------------------------------------------------------
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
