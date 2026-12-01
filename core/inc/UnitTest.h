// @file UnitTest.h
// @brief Main public header for the library.
//
// Include this single header to access the entire public API.
// Add your own public headers inside USER_SECTION 2 so that
// consumers only need `#include "UnitTest.h"`.
#pragma once

/// USER_SECTION_START 1

/// USER_SECTION_END

#include "UnitTest_info.h"

/// USER_SECTION_START 2
#include "Test.h"
#ifdef UNITTEST_UIA_ENABLED
#include "gui/UnitTest_Uia.h"
#endif
/// USER_SECTION_END