// @file UnitTest_Uia.h
// @brief Cross-process black-box driving via Windows UI Automation.
//
// Unlike the Gui module, which sends synthetic Qt events straight to a widget inside the same
// process as the test, this module talks to the target through the OS accessibility tree
// (`IUIAutomation`). The process under test is a separate, running executable — launched or
// attached to by PID/window title — found and driven purely from the outside.
//
// COMPILED ONLY WHEN ASKED FOR, same contract as the Gui module: this file lives inside core/,
// which the library target globs, but the UnitTest library itself does not depend on COM/UIA by
// default. Everything below is behind UNITTEST_UIA_ENABLED.
//
// Every function returns false/empty/0 on failure rather than throwing or asserting — the calling
// test decides what a failure means.
#pragma once

#ifdef UNITTEST_UIA_ENABLED

#include <UIAutomationClient.h>
#include <UIAutomationCoreApi.h>
#include <windows.h>

#include <functional>
#include <string>
#include <vector>

namespace UnitTest
{
	namespace Uia
	{
		// ---------------------------------------------------------------- session

		// Idempotent: CoInitializeEx + IUIAutomation instantiation, safe to call repeatedly.
		bool isAvailable();
		// Starts exePath, returns its PID, or 0 on failure. Does not wait for a main window — that
		// belongs to findWindow() (a later task).
		DWORD launch(const std::string& exePath, const std::string& args = "");
		// Attaches to an already-running process by PID. Validates the PID is alive and usable;
		// IUIAutomation itself is process-wide, so this is really just "remember this PID is good".
		bool attach(DWORD pid);
		// Finds a top-level window by exact title, then attaches to its owning process.
		bool attachByWindowTitle(const std::string& title);
		// Releases COM interfaces. Terminates the process if (and only if) this module launched it.
		// Safe to call repeatedly or without ever calling anything else first.
		void shutdown();

		// ---------------------------------------------------------------- element

		// Thin RAII wrapper around IUIAutomationElement*, releasing it on destruction. Move-only: a
		// copy would need its own AddRef(), and nothing here needs to share ownership.
		class UiaElement
		{
		public:
			UiaElement();
			// Takes ownership of an existing reference (e.g. a UIA "out" parameter) without AddRef().
			explicit UiaElement(IUIAutomationElement* element);
			UiaElement(const UiaElement&) = delete;
			UiaElement& operator=(const UiaElement&) = delete;
			UiaElement(UiaElement&& other) noexcept;
			UiaElement& operator=(UiaElement&& other) noexcept;
			~UiaElement();

			bool isValid() const;
			IUIAutomationElement* get() const;
			// Hands ownership to the caller: internal pointer becomes null, Release() is NOT called.
			IUIAutomationElement* release();

		private:
			IUIAutomationElement* m_element;
		};

		// ---------------------------------------------------------------- finding

		// A UIA CONTROLTYPEID (e.g. UIA_ButtonControlTypeId) — passed straight through, not wrapped.
		using ControlType = long;

		// Polls (Sleep-based backoff) for a top-level window with an exact title match, then falls
		// back to an exact window-class match. Empty/invalid UiaElement on timeout.
		UiaElement findWindow(const std::string& titleOrClass, int timeoutMs = 5000);
		// By AutomationId (UIA's equivalent of Qt's objectName). root == nullptr searches from the
		// desktop root.
		UiaElement findElement(const UiaElement* root, const std::string& automationId);
		// By what the user reads: a button's caption, a label's text.
		UiaElement findElementByName(const UiaElement* root, const std::string& name);
		// Every element of a control type, in tree order — for "the third item in this toolbar".
		std::vector<UiaElement> findElementsByControlType(const UiaElement* root, ControlType type);
		// Indented text dump of the accessibility tree, for diagnosing a failed lookup. root ==
		// nullptr starts from the desktop.
		std::string dumpElementTree(const UiaElement* root = nullptr);

		// ---------------------------------------------------------------- driving

		// InvokePattern::Invoke() -- buttons, menu items. False if the element has no InvokePattern.
		bool invoke(const UiaElement& element);
		// ValuePattern::SetValue() -- edit controls. Falls back to clickAt() + Unicode keystroke
		// injection if the element has no ValuePattern.
		bool setValue(const UiaElement& element, const std::string& text);
		// TogglePattern -- checkboxes. Only calls Toggle() if the current state differs from
		// desiredState, so an already-correct checkbox is left alone.
		bool toggle(const UiaElement& element, bool desiredState);
		// SelectionItemPattern::Select().
		bool select(const UiaElement& element);
		// Finds a child of listOrCombo by name, then select()s it. False if not found.
		bool selectItemByName(const UiaElement& listOrCombo, const std::string& itemName);
		// ExpandCollapsePattern -- tree items, combo dropdowns.
		bool expand(const UiaElement& element);
		bool collapse(const UiaElement& element);
		// ScrollItemPattern::ScrollIntoView() -- before clicking something off-screen.
		bool scrollIntoView(const UiaElement& element);
		// Pattern-less fallback: reads BoundingRectangle and injects a real click at its center --
		// same approach as the Gui module's clickReal(), for custom-drawn/non-standard controls.
		bool clickAt(const UiaElement& element);

		// ---------------------------------------------------------------- windows and dialogs

		// Sleep-based backoff poll (50ms -> 500ms cap) until predicate() returns true or
		// timeoutMs elapses. No COM dependency -- usable even before isAvailable().
		bool waitFor(const std::function<bool()>& predicate, int timeoutMs = 2000);
		// Spawns a detached background thread that waits for a window matching titleOrClass (via
		// findWindow()) and invokes action with it. Register this BEFORE triggering whatever
		// blocking action (e.g. invoke() on a button that opens a modal MessageBox) causes the
		// window to appear -- returns immediately, never calls action if the window never shows up.
		void onNextWindow(const std::string& titleOrClass,
			const std::function<void(UiaElement&)>& action, int timeoutMs = 5000);
		// WindowPattern::Close(). False if the element has no WindowPattern.
		bool closeWindow(const UiaElement& element);

		// ---------------------------------------------------------------- diagnostics

		// BitBlt's the element's bounding rect to a BMP file. Only for diagnosing a failure -- a
		// passing test needs no picture.
		bool saveScreenshot(const UiaElement& element, const std::string& filePath);
	}
}

#endif // UNITTEST_UIA_ENABLED
