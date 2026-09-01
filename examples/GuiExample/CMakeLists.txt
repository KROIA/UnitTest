##
## GUI testing example — the only target in this repository that needs Qt.
##
## The UnitTest library itself is Qt-free and stays that way. The GUI driver lives in core/ but is
## behind UNITTEST_GUI_ENABLED, so the library build compiles it to nothing. A project that wants GUI
## testing does what this example does: define the macro, add QtWidgets, compile the one .cpp in.
##

## USER_SECTION_START 1

set(GUI_INC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../core/inc/gui")
set(GUI_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../core/src/gui")
include_directories(${GUI_INC_DIR})
list(APPEND ADDITONAL_SOURCES "${GUI_SRC_DIR}/UnitTest_Gui.cpp")
add_definitions(-DUNITTEST_GUI_ENABLED)

## USER_SECTION_END

## This example needs the widget toolkit, unlike the rest of the repository.
set(QT_MODULES
    Core
    Gui
    Widgets
)

## USER_SECTION_START 2

## USER_SECTION_END

set(QT_ENABLE ON)
set(QT_DEPLOY ON)

## USER_SECTION_START 3

## USER_SECTION_END

list(APPEND ADDITIONAL_LIBRARIES UnitTest_static)

## USER_SECTION_START 4

## USER_SECTION_END

## Do not change the first 2 parameters
##             Do not change      Do not change
##                 V                  V
exampleMaster(${LIBRARY_NAME} ${LIB_PROFILE_DEFINE} ${QT_ENABLE} ${QT_DEPLOY} "${QT_MODULES}" "${ADDITONAL_SOURCES}" "${ADDITIONAL_LIBRARIES}" "${INSTALL_BIN_PATH}")

## USER_SECTION_START 5

## USER_SECTION_END
