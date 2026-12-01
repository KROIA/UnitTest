// UIA (Windows UI Automation) cross-process testing example for the UnitTest library.
//
// The Gui module (see examples/GuiExample) drives a widget that lives in the SAME process as the
// test -- synthetic Qt events go straight to it. This module is the other layer: it drives a
// SEPARATE, already-running process purely from the outside, through the OS accessibility tree
// (IUIAutomation). That is the only thing that proves the cross-process path actually works end
// to end, which is the whole point of this example.
//
// To keep this a single self-contained target (no second build, no Qt, no .rc resource file) the
// SAME compiled .exe plays both roles, picked by a command-line flag:
//   - no flag:    test-driver mode. Launches a copy of itself with "--child", finds its window
//                 through UIA, clicks its button, and asserts the label changed -- across the
//                 process boundary.
//   - "--child":  throwaway target mode. Opens one small native Win32 window (a button and a
//                 label, built with plain CreateWindowExA -- no dialog resource needed) and waits
//                 to be driven. Not a test runner; just a dumb UI target.
#include "UnitTest.h"

#include <windows.h>

#include <iostream>
#include <string>

namespace
{
	constexpr int ID_BUTTON = 101;
	constexpr int ID_LABEL = 102;
	const char* const WINDOW_CLASS_NAME = "UiaExampleChildWindow";
	const char* const WINDOW_TITLE = "UIA Example Target";

	// Minimal WNDPROC: only WM_DESTROY (quit) and WM_COMMAND (button click) matter here, everything
	// else goes to DefWindowProcA untouched.
	LRESULT CALLBACK childWindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
	{
		switch (message)
		{
		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;
		case WM_COMMAND:
			if (LOWORD(wParam) == ID_BUTTON)
			{
				// The label's caption IS the observable result -- the test driver reads it back
				// through UIA's Name property via findElementByName(), the same way a real user
				// would read it off the screen.
				HWND label = GetDlgItem(hwnd, ID_LABEL);
				if (label)
				{
					SetWindowTextA(label, "Clicked!");
				}
			}
			return 0;
		default:
			return DefWindowProcA(hwnd, message, wParam, lParam);
		}
	}

	// Child mode: create the throwaway window, pump messages until it is closed.
	int runChildMode(HINSTANCE instance)
	{
		WNDCLASSA windowClass = {};
		windowClass.lpfnWndProc = childWindowProc;
		windowClass.hInstance = instance;
		windowClass.lpszClassName = WINDOW_CLASS_NAME;
		windowClass.hCursor = LoadCursorA(nullptr, IDC_ARROW);
		windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
		RegisterClassA(&windowClass);

		HWND window = CreateWindowExA(0, WINDOW_CLASS_NAME, WINDOW_TITLE,
			WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 320, 160,
			nullptr, nullptr, instance, nullptr);
		if (!window)
		{
			return 1;
		}

		CreateWindowExA(0, "BUTTON", "Click me", WS_CHILD | WS_VISIBLE,
			20, 20, 120, 30, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_BUTTON)),
			instance, nullptr);
		CreateWindowExA(0, "STATIC", "Not clicked", WS_CHILD | WS_VISIBLE,
			20, 70, 200, 30, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_LABEL)),
			instance, nullptr);

		ShowWindow(window, SW_SHOW);
		UpdateWindow(window);

		MSG msg;
		while (GetMessageA(&msg, nullptr, 0, 0) > 0)
		{
			TranslateMessage(&msg);
			DispatchMessageA(&msg);
		}
		return 0;
	}
}

// The test itself: one TEST_FUNCTION that launches the throwaway window as a child process and
// drives it entirely through UnitTest::Uia -- never touching its HWNDs or window procedure
// directly, same as a real black-box test never could.
class TST_UiaExample : public UnitTest::Test
{
	TEST_CLASS(TST_UiaExample)
public:
	TST_UiaExample()
		: Test("TST_UiaExample")
	{
		ADD_TEST(TST_UiaExample::clickingTheButtonUpdatesTheLabelAcrossProcesses);
	}

private:

	TEST_FUNCTION(clickingTheButtonUpdatesTheLabelAcrossProcesses)
	{
		TEST_START;

		char ownPath[MAX_PATH] = {};
		GetModuleFileNameA(nullptr, ownPath, MAX_PATH);

		DWORD pid = UnitTest::Uia::launch(ownPath, "--child");
		TEST_ASSERT_M(pid != 0, "failed to launch a copy of this executable as the child process");

		// launch() does not itself call isAvailable() -- CoInitializeEx/IUIAutomation setup has to
		// be requested explicitly before any other UIA call.
		TEST_ASSERT(UnitTest::Uia::isAvailable());

		// Scoped so every UiaElement below (window/button/clickedLabel) is destroyed -- releasing
		// its live IUIAutomationElement COM pointer -- before shutdown() below calls CoUninitialize().
		// Releasing a COM pointer after CoUninitialize() on its thread is undefined behavior.
		{
			UnitTest::Uia::UiaElement window = UnitTest::Uia::findWindow(WINDOW_TITLE, 5000);
			TEST_ASSERT_M(window.isValid(), "never found the child window via UIA");

			// Living documentation: show what a real dumpElementTree() looks like against a real,
			// separate-process window.
			std::cout << "--- child window element tree ---\n"
				<< UnitTest::Uia::dumpElementTree(&window) << "----------------------------------\n";

			UnitTest::Uia::UiaElement button = UnitTest::Uia::findElementByName(&window, "Click me");
			TEST_ASSERT_M(button.isValid(), "could not find the button by name");

			TEST_ASSERT_M(UnitTest::Uia::invoke(button), "InvokePattern::Invoke() failed on the button");

			// The click is handled by the child process's own message loop asynchronously, so poll for
			// the result rather than checking once immediately -- exactly what waitFor() is for.
			UnitTest::Uia::UiaElement clickedLabel;
			const bool labelUpdated = UnitTest::Uia::waitFor(
				[&]()
				{
					clickedLabel = UnitTest::Uia::findElementByName(&window, "Clicked!");
					return clickedLabel.isValid();
				},
				2000);
			TEST_ASSERT_M(labelUpdated, "the label never read back \"Clicked!\" after the button was invoked");

			// Diagnostic only -- a headless build agent may have no real display surface to BitBlt
			// from, so this is not something the test should fail over.
			const bool screenshotOk =
				UnitTest::Uia::saveScreenshot(window, "uia_example_screenshot.bmp");
			std::cout << "Screenshot " << (screenshotOk ? "saved" : "skipped (no display surface?)")
				<< " to uia_example_screenshot.bmp\n";

			UnitTest::Uia::closeWindow(window);
		}

		// Documented cleanup path: terminates the process this module itself launched.
		// Note: an early TEST_ASSERT_M failure above returns out of the whole function, skipping
		// this call -- pre-existing, out of scope here.
		UnitTest::Uia::shutdown();
	}
};

TEST_INSTANTIATE(TST_UiaExample);

int main(int argc, char* argv[])
{
	if (argc > 1 && std::string(argv[1]) == "--child")
	{
		return runChildMode(GetModuleHandleA(nullptr));
	}

	std::cout << "Running UIA example: driving a separate, already-running process end to end "
		"through Windows UI Automation.\n\n";

	UnitTest::Test::TestResults results;
	UnitTest::Test::runAllTests(results);
	UnitTest::Test::printResults(results);

	return results.getSuccess() ? 0 : 1;
}
