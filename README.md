# UnitTest
## Table of content
- [Overview](#overview)
- [Hirarchy](#hirarchy)
- [Test class](#test-class)
- [Test function macros](#test-function-macros)
- [Run the test classes ](#run-the-test-classes)
- [GUI testing](#gui-testing)
--------------
## Overview
This is a simple unit test library.<br>
Test results will be printed to the console.<br>
## Hirarchy
Unit tests are splitted in multiple parts.<br>
The first layer is the unit test project with its executable.<br>
The second layer is the test class.<br>
The thirt layer is the test function inside the test class.<br>

A test class contains multiple test functions.<br>
A test application contains multiple test classes.<br>

-------
## Test class
The test class holds multiple test functions which are called in the same order as they are registered using the **ADD_TEST** macro.<br>
Only registered functions are called automaticly by the unit test engine.
``` c++
#include "UnitTest.h"

class TST_simple : public UnitTest::Test
{
    TEST_CLASS(TST_simple)      // [1]
    public:
    TST_simple()
	: Test("TST_simple")    // [2]
    {
        // [3]
        ADD_TEST(TST_simple::test1);
    }
    private:
    // Test function
    TEST_FUNCTION(test1)
    {
	TEST_START;             // [4]

	int a = 0;
	TEST_MESSAGE("is a == 0?");
	TEST_ASSERT(a == 0);
    }
};
TEST_INSTANTIATE(TST_simple);   // [5]
```
This is a simple test class with one test function.<br>
1. Test class declaration macro.<br>
2. Constructor of the base with the name of the test.<br>
3. Registering the test memberfunctions. All test cases must be added using this macro.<br>
    If a test function gets added multiple times, it is executed multiple times.<br>
4. Each test function starts with the **TEST_START** macro.<br>
5. Each test class needs a static instantiation to be available for the unittest enginge.<br>
    This is done using the **TEST_INSTANTIATE** macro.<br>


    
### Test function macros
Inside a test function macros can be used to generate fails on specific conditions.
- **TEST_COMPARE(a, b)**<br>
Compares a and b for equality. Fails if, a != b.
- **TEST_COMPARE_F(a, b, margin)**<br>
Compares a and b for equality, taking a margin in to account.
Fails if abs(a - b) > abs(margin)
- **TEST_ASSERT(condition)**<br>
Checks if the condition is true. Fails if condition != true.
- **TEST_ASSERT_M(condition, assertMessage)**<br>
Same as TEST_ASSERT, but lets you specify the text that will be displayed on failure.
- **TEST_FAIL(assertMessage)**<br>
Will fail and display the assertMessage to the console.
- **TEST_MESSAGE(msg)**<br>
Will never fail, only prints a message to the console.

Here you can see an example test case for the macros:
``` c++
TEST_FUNCTION(test1)
{
    TEST_START;

    TEST_MESSAGE("Using macro TEST_COMPARE");
    TEST_COMPARE(5, 5); // passes
    TEST_COMPARE(5, 4); // fails
    TEST_MESSAGE("");

    TEST_MESSAGE("Using macro TEST_COMPARE_F");
    TEST_COMPARE_F(5.5, 5.5, 0.001); // passes
    TEST_COMPARE_F(5.5, 5.4, 0.001); // fails
    TEST_MESSAGE("");

    TEST_MESSAGE("Using macro TEST_ASSERT");
    TEST_ASSERT(true); // passes
    TEST_ASSERT(false); // fails
    TEST_MESSAGE("");

    TEST_MESSAGE("Using macro TEST_ASSERT_M");
    TEST_ASSERT_M(true, "shuld not be visible to the console"); // passes
    TEST_ASSERT_M(false, "shuld be visible to the console"); // fails
    TEST_MESSAGE("");

    TEST_MESSAGE("Using macro TEST_FAIL");
    TEST_FAIL("Failed because of something"); // fails		
}
```

<img src="documentation/output2.png" alt="Overview" width="500"/>


-------
## Run the test classes 
``` c++
#include <iostream>
#include "UnitTest.h"

// Include test classes
#include "TST_simple.h"

int main(int argc, char* argv[])
{
    std::cout << "Running "<< UnitTest::Test::getTests().size() << " tests...\n";
    UnitTest::Test::TestResults results;    // Create a container that holds the test results
    UnitTest::Test::runAllTests(results);   // Runs all tests
    UnitTest::Test::printResults(results);  // Prints the testresult to the console

    return results.getSuccess();
}
```
`printResults` ends with a totals line: `Totals: <n> tests, <p> passed, <f> failed (<c> classes)`;
`Test::countTotals(results)` returns the same numbers.<br>
The output of tests can look like this:

<img src="documentation/output.png" alt="Overview" width="500"/>


-------
## GUI testing
Qt widgets can be driven directly from a test: click buttons, type into fields, pick table rows,
walk menus and answer dialogs — without screenshots and without hard-coded pixel coordinates.<br>

Widgets are addressed by their **objectName** (the name Qt Designer gives them) or by the text the
user reads, and every position is resolved from the widget at run time. Moving a widget or
re-arranging a layout therefore does not break a test; renaming a widget does, which is the point.<br>

### Enabling it
The library itself stays Qt-free. The GUI driver lives in `core/inc/gui` and `core/src/gui` behind
the **UNITTEST_GUI_ENABLED** macro, so it compiles to nothing unless a project asks for it.<br>
In the test target that wants it:
``` cmake
set(QT_MODULES Core Gui Widgets)
set(QT_ENABLE ON)

include_directories(${UNITTEST_DIR}/core/inc/gui)
list(APPEND ADDITONAL_SOURCES "${UNITTEST_DIR}/core/src/gui/UnitTest_Gui.cpp")
add_definitions(-DUNITTEST_GUI_ENABLED)
```
A complete, runnable setup is in `examples/GuiExample`.<br>

### A test
``` c++
#include "UnitTest.h"
#include "UnitTest_Gui.h"

TEST_FUNCTION(fillingTheFormAddsAnOrderLine)
{
    TEST_START;

    OrderWindow window;                                   // the widget under test
    TEST_ASSERT(UnitTest::Gui::showAndWait(&window));      // shown, mapped and exposed, not just show()

    TEST_ASSERT(UnitTest::Gui::type(UnitTest::Gui::find<QLineEdit>("partEdit", &window), "LM358DR"));
    TEST_ASSERT(UnitTest::Gui::setSpinValue(UnitTest::Gui::find<QSpinBox>("quantitySpin", &window), 25));
    TEST_ASSERT(UnitTest::Gui::selectComboText(UnitTest::Gui::find<QComboBox>("supplierCombo", &window), "Digi-Key"));
    TEST_ASSERT(UnitTest::Gui::click(UnitTest::Gui::find<QPushButton>("addButton", &window)));

    TEST_COMPARE(UnitTest::Gui::find<QListWidget>("basketList", &window)->count(), 1);
}
```
`UnitTest::Gui::ensureApplication()` creates the `QApplication` if the test binary has none.<br>
`showAndWait` does not wait for activation; use `waitFor([&] { return window.isActiveWindow(); })` for that.<br>

### Background mode (default)
GUI tests do not steal the desktop: windows they open are shown but never take the OS foreground or
keyboard focus, and stay behind your other windows, so you can keep working while a suite runs.
Inside Qt the test still sees normal activation — `QApplication::activeWindow()`, `focusWidget()`
and what depends on them behave as if the window had been activated, and when the active window
hides, activation goes back to its parent or the previously active window.<br>
On Windows this redirects the activation calls (`SetForegroundWindow`, `SetActiveWindow`, `SetFocus`,
`BringWindowToTop`, `ShowWindow`, `SetWindowPos`) of the Qt DLLs and the test exe. It is installed by
`ensureApplication()` and `showAndWait()`, so call one of them before the first window is shown.
Elsewhere it does nothing.<br>
``` c++
UnitTest::Gui::setBackgroundMode(false);               // off from here on
{
    UnitTest::Gui::BackgroundModeGuard foreground(false); // off for one test, restored afterwards
}
```
`UNITTEST_GUI_FOREGROUND=1` in the environment turns it off for a whole run (debugging).<br>
The **real-input** functions (`clickReal`, `typeReal`, ...) need the foreground: in background mode
they take it for the duration of the call, give it back to your application afterwards, and return
`false` (with a printed reason) when Windows refuses the foreground — rather than clicking into
whatever is in front. `typeReal` types into the window Qt considers active.<br>
`ensureApplication()` also turns tooltip animations off, so `QToolTip::isVisible()` is true right
after a hover instead of after the animation.<br>

### What the driver offers
**Finding**<br>
`find<T>(objectName)`, `findWidget`, `findWidgetByText`, `findChildrenOfClass`, `findAction`,
`dumpWidgetTree` — print the last one when a lookup fails, it shows what the tree actually holds.<br>

**Input**<br>
`click`, `clickAt`, `doubleClick`, `rightClick`, `hover`, `wheel`, `drag`, `dragBetween`,
`type`, `clearAndType`, `keyClick`, `keySequence`.<br>

**Common widgets**, driven through their UI so `toggled` / `editingFinished` handlers really run<br>
`setChecked`, `selectComboText`, `selectComboIndex`, `setSpinValue`, `setSliderValue`,
`selectTab`, `triggerAction`, `triggerMenuPath({"File","Export","CSV..."})`.<br>

**Item views**, addressed by what is on screen instead of an index nobody can see<br>
`rowWithText`, `cellText`, `rowCount`, `columnCount`, `clickCell`, `doubleClickCell`,
`clickRowWithText`, `selectRow`, `dragRow`, `findTreeItem`/`clickTreeItem` by text path,
`clickListItem`. Cells are scrolled into view before they are clicked.<br>

**Windows and dialogs**<br>
`waitFor`, `waitForWidget`, `waitForWindowOfClass`, `waitForClosed`, `closeWindow`.<br>
`selectComboText`/`selectComboIndex` emit `activated()` like a user pick.<br>
A modal dialog blocks in `exec()`, so what should happen to it is registered **before** the
blocking call:
``` c++
UnitTest::Gui::onNextMessageBox("&Yes");                  // answers the confirmation
UnitTest::Gui::click(UnitTest::Gui::find<QPushButton>("clearButton", &window));

UnitTest::Gui::onNextWindow("myDialog", [](QWidget*)      // fills a dialog in and accepts it
{
    UnitTest::Gui::type(UnitTest::Gui::find<QLineEdit>("quantityEdit"), "12");
    UnitTest::Gui::click(UnitTest::Gui::findWidgetByText("OK"));
});
dialog.exec();
```
A registration whose window never appeared keeps polling until its timeout and could act on a later
test's window: call `UnitTest::Gui::cancelPending()` at the end of a test (e.g. in `onTestsEnd()`).<br>

### Watch mode
By default everything runs at full speed and windows flash past in milliseconds. One call makes the
same test followable by a human — useful while writing a test, or when showing someone what it does:
``` c++
UnitTest::Gui::setStepDelay(650);          // 0 = full speed, the default
UnitTest::Gui::setHighlightEnabled(true);  // marks the widget about to be driven
UnitTest::Gui::narrate("Filling in an order line");   // printed only in watch mode
```
Every action then pauses afterwards, text appears letter by letter, and a translucent marker is
drawn over the target. The marker is a separate overlay window, never a stylesheet on the widget
under test — that widget's own stylesheet may carry meaning.<br>
`examples/GuiExample` runs in watch mode by default and takes `--fast` for the CI behaviour.<br>

### Three layers of GUI testing
Three ways to drive a UI, and they solve different problems:<br>

| Layer | Lives in | Drives | Enable with | Example |
|---|---|---|---|---|
| **Synthetic** (`click`, `type`, ...) | Same process as the test | `QWidget*` directly, via `QMouseEvent`/`QKeyEvent` | `UNITTEST_GUI_ENABLED` (`QT_ENABLE`) | `examples/GuiExample` |
| **Real input** (`clickReal`, `typeReal`, `dragReal`, ...) | Same process as the test | The same `QWidget*`, but through real OS cursor/keyboard injection | `UNITTEST_GUI_ENABLED` (`QT_ENABLE`) | `examples/GuiExample` |
| **UIA** (`UnitTest::Uia::...`) | Separate, already-running process | Whatever the OS accessibility tree exposes (`IUIAutomation`), Qt or not | `UNITTEST_UIA_ENABLED` (`UIA_ENABLE`) | `examples/UiaExample` |

**Decision rule:** use synthetic by default; reach for real input only to prove the real-input path
itself still works end to end; reach for UIA only to test the shipped `.exe` as a separate process,
or to drive a non-Qt/native control the synthetic layer cannot touch.<br>

- **Synthetic** (`click`, `type`, ...) builds `QMouseEvent`/`QKeyEvent` and sends it straight to the
widget. The cursor does not move, no window needs focus, nothing on the desktop is disturbed, and
it runs at full speed. **This is what a test suite should use.**<br>
- **Real** (`clickReal`, `doubleClickReal`, `dragReal`, `typeReal`, `moveCursorReal`) asks the widget
where it is on screen and injects driver-level input there. It proves the whole stack, including
that the widget is genuinely hittable and not covered by something else — but it needs the window
to be foreground and the cursor undisturbed, so **anything else using the desktop can break it**
(in background mode it takes the foreground only for the call, see above).
Keep it out of the default suite, or gate it behind an environment variable. Windows only for now;
it returns `false` on other platforms.<br>
- **UIA** (`UnitTest::Uia`, `core/inc/gui/UnitTest_Uia.h`) drives a **separate** process purely from
the outside, through the Windows accessibility tree (`IUIAutomation`) — `launch`/`attach`/
`attachByWindowTitle` to get hold of it, `findWindow`/`findElement`/`findElementByName`/
`findElementsByControlType` to locate an element (wrapped in the move-only `UiaElement`), then
`invoke`/`setValue`/`toggle`/`select`/`selectItemByName`/`expand`/`collapse`/`scrollIntoView`/
`clickAt` to drive it, with `waitFor`/`onNextWindow`/`closeWindow` for timing and dialogs. No Qt
dependency at all, so it is the only layer that can test a compiled binary as a black box or reach a
native control the Gui module never sees. Needs the `UIA_ENABLE` CMake option (`UNITTEST_UIA_ENABLED`),
mirroring how `QT_ENABLE` gates the Gui module. A complete, runnable setup — launching a throwaway
native window as a child process and driving it end to end — is in `examples/UiaExample`.<br>

### Things worth knowing
- A **hidden or disabled** widget always refuses input and the call returns `false`. A test that
"clicks" what a user could not click is worse than no test.<br>
- Check boxes and radio buttons are clicked on the rect the style says reacts, not on the widget
centre — a layout stretches them across the row while only the indicator and label are clickable.<br>
- Spin box values are typed and committed by **focus-out, not Return**: inside a `QDialog`, Return
triggers the default button and would close the dialog the test is filling in.<br>
- Never `sleep` in a GUI test. `waitFor(predicate, timeoutMs)` keeps the event loop running, which
is what the widget needs in order to react.<br>
- Native file dialogs cannot be driven; set `QFileDialog::DontUseNativeDialog` in code under test.<br>


## Changelog

| Version | Date | Summary |
|---|---|---|
| [1.2.0](changelogs/1.2.0.md) | 2026-12-12 | GUI background mode by default (tests no longer steal the foreground), totals line after a run, combo `activated()`, `cancelPending()`, `showAndWait` waits for expose |
| [1.1.0](changelogs/1.1.0.md) | 2026-12-01 | UIA black-box testing module (`UnitTest::Uia`), `UIA_ENABLE` CMake option, `UiaExample`; `TEST_COMPARE_F` margin message fix |

