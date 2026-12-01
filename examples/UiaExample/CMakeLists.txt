##
## UIA testing example — proves the cross-process Windows UI Automation module (core/.../UnitTest_Uia.*)
## by launching a copy of its own executable and driving it from the outside, through the OS
## accessibility tree.
##
## Unlike GuiExample this target needs no Qt at all. The project's global UIA_ENABLE option now
## defaults ON, and core/CMakeLists.txt has been fixed to expose core/inc/gui on its include path
## and to link the needed COM libs (UIAutomationCore, Ole32, OleAut32) whenever UIA_ENABLE is ON.
## So this example just needs set(UIA_ENABLE ON) + add_definitions(-DUNITTEST_UIA_ENABLED) below
## (needed so main.cpp's own UNITTEST_UIA_ENABLED-guarded code compiles, and as a safety net in case
## someone builds with the global option explicitly OFF) and a normal link against UnitTest_static —
## no self-contained copy of UnitTest_Uia.cpp is needed anymore.
##

## USER_SECTION_START 1

## USER_SECTION_END

set(QT_ENABLE OFF)

## USER_SECTION_START 2

## USER_SECTION_END

set(UIA_ENABLE ON)
add_definitions(-DUNITTEST_UIA_ENABLED)

## USER_SECTION_START 3

## USER_SECTION_END

list(APPEND ADDITIONAL_LIBRARIES UnitTest_static)

## USER_SECTION_START 4

## USER_SECTION_END

## Do not change the first 2 parameters
##             Do not change      Do not change
##                 V                  V
exampleMaster(${LIBRARY_NAME} ${LIB_PROFILE_DEFINE} ${QT_ENABLE} OFF "${QT_MODULES}" "${ADDITONAL_SOURCES}" "${ADDITIONAL_LIBRARIES}" "${INSTALL_BIN_PATH}")

## USER_SECTION_START 5

## USER_SECTION_END
