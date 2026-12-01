// The guard wraps the include as well: without UNITTEST_UIA_ENABLED this file must compile to
// nothing at all, including not looking for a header that is not on the library's include path.
#ifdef UNITTEST_UIA_ENABLED

#include "UnitTest_Uia.h"

#include <UIAutomationClient.h>
#include <UIAutomationCoreApi.h>
#include <windows.h>

#include <thread>

namespace UnitTest
{
	namespace Uia
	{
		namespace
		{
			// The IUIAutomation instance and whether this module is the one that called
			// CoInitializeEx live for the whole process, hence the statics.
			IUIAutomation* g_automation = nullptr;
			bool g_comInitializedByUs = false;

			// Only set when launch() itself started the process, so shutdown() knows it is allowed
			// to terminate it. A process merely attached to is never ours to kill.
			PROCESS_INFORMATION g_launchedProcess = {};
			bool g_haveLaunchedProcess = false;

			bool pidIsRunning(DWORD pid)
			{
				HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
				if (!process)
				{
					return false;
				}
				DWORD exitCode = 0;
				const bool alive = GetExitCodeProcess(process, &exitCode) && exitCode == STILL_ACTIVE;
				CloseHandle(process);
				return alive;
			}
		}

		bool isAvailable()
		{
			if (!g_comInitializedByUs)
			{
				const HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
				// S_OK: we initialized it. S_FALSE: already initialized, compatible mode, also fine.
				// RPC_E_CHANGED_MODE: someone else initialized a different threading model — not ours
				// to fight with, treat as a soft failure.
				if (hr == S_OK || hr == S_FALSE)
				{
					g_comInitializedByUs = true;
				}
				else
				{
					return false;
				}
			}
			if (!g_automation)
			{
				CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER,
					IID_IUIAutomation, reinterpret_cast<void**>(&g_automation));
			}
			return g_automation != nullptr;
		}

		DWORD launch(const std::string& exePath, const std::string& args)
		{
			std::string commandLine = exePath;
			if (!args.empty())
			{
				commandLine += " ";
				commandLine += args;
			}
			STARTUPINFOA startupInfo = {};
			startupInfo.cb = sizeof(startupInfo);
			PROCESS_INFORMATION processInfo = {};
			// CreateProcessA may rewrite the command line buffer, so it needs to be mutable.
			const BOOL ok = CreateProcessA(nullptr, commandLine.data(), nullptr, nullptr, FALSE, 0,
				nullptr, nullptr, &startupInfo, &processInfo);
			if (!ok)
			{
				return 0;
			}
			// Returns the PID immediately rather than waiting for a main window — waiting for a
			// window to be ready belongs to findWindow() in a later task.
			if (g_haveLaunchedProcess)
			{
				CloseHandle(g_launchedProcess.hProcess);
				CloseHandle(g_launchedProcess.hThread);
			}
			g_launchedProcess = processInfo;
			g_haveLaunchedProcess = true;
			return processInfo.dwProcessId;
		}

		bool attach(DWORD pid)
		{
			return isAvailable() && pidIsRunning(pid);
		}

		bool attachByWindowTitle(const std::string& title)
		{
			const HWND window = FindWindowA(nullptr, title.c_str());
			if (!window)
			{
				return false;
			}
			DWORD pid = 0;
			GetWindowThreadProcessId(window, &pid);
			return pid != 0 && attach(pid);
		}

		void shutdown()
		{
			if (g_haveLaunchedProcess)
			{
				TerminateProcess(g_launchedProcess.hProcess, 0);
				CloseHandle(g_launchedProcess.hProcess);
				CloseHandle(g_launchedProcess.hThread);
				g_launchedProcess = PROCESS_INFORMATION{};
				g_haveLaunchedProcess = false;
			}
			if (g_automation)
			{
				g_automation->Release();
				g_automation = nullptr;
			}
			if (g_comInitializedByUs)
			{
				CoUninitialize();
				g_comInitializedByUs = false;
			}
		}

		UiaElement::UiaElement()
			: m_element(nullptr)
		{
		}

		UiaElement::UiaElement(IUIAutomationElement* element)
			: m_element(element)
		{
		}

		UiaElement::UiaElement(UiaElement&& other) noexcept
			: m_element(other.m_element)
		{
			other.m_element = nullptr;
		}

		UiaElement& UiaElement::operator=(UiaElement&& other) noexcept
		{
			if (this != &other)
			{
				if (m_element)
				{
					m_element->Release();
				}
				m_element = other.m_element;
				other.m_element = nullptr;
			}
			return *this;
		}

		UiaElement::~UiaElement()
		{
			if (m_element)
			{
				m_element->Release();
			}
		}

		bool UiaElement::isValid() const
		{
			return m_element != nullptr;
		}

		IUIAutomationElement* UiaElement::get() const
		{
			return m_element;
		}

		IUIAutomationElement* UiaElement::release()
		{
			IUIAutomationElement* released = m_element;
			m_element = nullptr;
			return released;
		}

		namespace
		{
			// Builds a VT_BSTR VARIANT for a property condition. Caller must VariantClear() it.
			VARIANT bstrVariant(const std::string& value)
			{
				VARIANT variant;
				VariantInit(&variant);
				variant.vt = VT_BSTR;
				const int wideLen = MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, nullptr, 0);
				std::wstring wide(wideLen > 0 ? wideLen - 1 : 0, L'\0');
				if (wideLen > 1)
				{
					MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, &wide[0], wideLen);
				}
				variant.bstrVal = SysAllocString(wide.c_str());
				return variant;
			}

			// Element to search from: the given root, or the desktop root if none was given.
			// Returns true and fills outElement/outDesktop on success; outDesktop is only set (and
			// must be Release()d by the caller) when no root was given.
			bool resolveSearchRoot(const UiaElement* root, IUIAutomationElement** outElement,
				IUIAutomationElement** outDesktop)
			{
				*outDesktop = nullptr;
				if (root && root->isValid())
				{
					*outElement = root->get();
					return true;
				}
				if (FAILED(g_automation->GetRootElement(outDesktop)) || !*outDesktop)
				{
					return false;
				}
				*outElement = *outDesktop;
				return true;
			}

			// Shared body for findElement()/findElementByName(): one property condition, one
			// FindFirst() call, wrapped and returned as a UiaElement.
			UiaElement findByProperty(const UiaElement* root, PROPERTYID propertyId,
				const std::string& value)
			{
				if (!isAvailable())
				{
					return UiaElement();
				}
				IUIAutomationElement* searchRoot = nullptr;
				IUIAutomationElement* desktop = nullptr;
				if (!resolveSearchRoot(root, &searchRoot, &desktop))
				{
					return UiaElement();
				}
				VARIANT variant = bstrVariant(value);
				IUIAutomationCondition* condition = nullptr;
				const HRESULT hr =
					g_automation->CreatePropertyCondition(propertyId, variant, &condition);
				VariantClear(&variant);
				if (FAILED(hr) || !condition)
				{
					if (desktop)
					{
						desktop->Release();
					}
					return UiaElement();
				}
				IUIAutomationElement* found = nullptr;
				searchRoot->FindFirst(TreeScope_Descendants, condition, &found);
				condition->Release();
				if (desktop)
				{
					desktop->Release();
				}
				return UiaElement(found);
			}

			// Maps a handful of common control types to a short readable name; falls back to the
			// numeric id for anything less common, which is cheap and still useful.
			std::string controlTypeName(ControlType type)
			{
				switch (type)
				{
				case UIA_ButtonControlTypeId: return "Button";
				case UIA_EditControlTypeId: return "Edit";
				case UIA_CheckBoxControlTypeId: return "CheckBox";
				case UIA_ComboBoxControlTypeId: return "ComboBox";
				case UIA_ListControlTypeId: return "List";
				case UIA_ListItemControlTypeId: return "ListItem";
				case UIA_MenuControlTypeId: return "Menu";
				case UIA_MenuItemControlTypeId: return "MenuItem";
				case UIA_TabControlTypeId: return "Tab";
				case UIA_TabItemControlTypeId: return "TabItem";
				case UIA_TextControlTypeId: return "Text";
				case UIA_TreeControlTypeId: return "Tree";
				case UIA_TreeItemControlTypeId: return "TreeItem";
				case UIA_WindowControlTypeId: return "Window";
				case UIA_PaneControlTypeId: return "Pane";
				default: return "ControlType(" + std::to_string(type) + ")";
				}
			}

			std::string bstrToUtf8(BSTR value)
			{
				if (!value)
				{
					return std::string();
				}
				const int len = WideCharToMultiByte(CP_UTF8, 0, value, -1, nullptr, 0, nullptr, nullptr);
				std::string out(len > 0 ? len - 1 : 0, '\0');
				if (len > 1)
				{
					WideCharToMultiByte(CP_UTF8, 0, value, -1, &out[0], len, nullptr, nullptr);
				}
				return out;
			}

			// Recursive tree-walker dump, depth-bounded to avoid runaway output on a pathological
			// window. Mirrors the Gui module's dumpWidgetTree() output shape.
			void dumpInto(IUIAutomationTreeWalker* walker, IUIAutomationElement* element, int depth,
				std::string& out)
			{
				if (!element || depth > 10)
				{
					return;
				}
				CONTROLTYPEID controlType = 0;
				element->get_CurrentControlType(&controlType);
				BSTR name = nullptr;
				element->get_CurrentName(&name);
				BSTR automationId = nullptr;
				element->get_CurrentAutomationId(&automationId);

				out.append(depth * 2, ' ');
				out += controlTypeName(controlType);
				out += " \"" + bstrToUtf8(name) + "\"";
				const std::string id = bstrToUtf8(automationId);
				if (!id.empty())
				{
					out += " id=\"" + id + "\"";
				}
				out += "\n";
				SysFreeString(name);
				SysFreeString(automationId);

				IUIAutomationElement* child = nullptr;
				walker->GetFirstChildElement(element, &child);
				while (child)
				{
					dumpInto(walker, child, depth + 1, out);
					IUIAutomationElement* next = nullptr;
					walker->GetNextSiblingElement(child, &next);
					child->Release();
					child = next;
				}
			}
		}

		UiaElement findWindow(const std::string& titleOrClass, int timeoutMs)
		{
			if (!isAvailable())
			{
				return UiaElement();
			}
			const DWORD start = GetTickCount();
			DWORD waitMs = 50;
			for (;;)
			{
				HWND window = FindWindowA(nullptr, titleOrClass.c_str());
				if (!window)
				{
					window = FindWindowA(titleOrClass.c_str(), nullptr);
				}
				if (window)
				{
					IUIAutomationElement* element = nullptr;
					g_automation->ElementFromHandle(window, &element);
					if (element)
					{
						return UiaElement(element);
					}
				}
				if (GetTickCount() - start >= static_cast<DWORD>(timeoutMs))
				{
					return UiaElement();
				}
				Sleep(waitMs);
				waitMs = waitMs < 500 ? waitMs + 50 : waitMs;
			}
		}

		UiaElement findElement(const UiaElement* root, const std::string& automationId)
		{
			return findByProperty(root, UIA_AutomationIdPropertyId, automationId);
		}

		UiaElement findElementByName(const UiaElement* root, const std::string& name)
		{
			return findByProperty(root, UIA_NamePropertyId, name);
		}

		std::vector<UiaElement> findElementsByControlType(const UiaElement* root, ControlType type)
		{
			std::vector<UiaElement> results;
			if (!isAvailable())
			{
				return results;
			}
			IUIAutomationElement* searchRoot = nullptr;
			IUIAutomationElement* desktop = nullptr;
			if (!resolveSearchRoot(root, &searchRoot, &desktop))
			{
				return results;
			}
			VARIANT variant;
			VariantInit(&variant);
			variant.vt = VT_I4;
			variant.lVal = type;
			IUIAutomationCondition* condition = nullptr;
			const HRESULT hr =
				g_automation->CreatePropertyCondition(UIA_ControlTypePropertyId, variant, &condition);
			VariantClear(&variant);
			if (FAILED(hr) || !condition)
			{
				if (desktop)
				{
					desktop->Release();
				}
				return results;
			}
			IUIAutomationElementArray* array = nullptr;
			searchRoot->FindAll(TreeScope_Descendants, condition, &array);
			condition->Release();
			if (array)
			{
				int count = 0;
				array->get_Length(&count);
				for (int i = 0; i < count; ++i)
				{
					IUIAutomationElement* element = nullptr;
					array->GetElement(i, &element);
					results.emplace_back(element);
				}
				array->Release();
			}
			if (desktop)
			{
				desktop->Release();
			}
			return results;
		}

		std::string dumpElementTree(const UiaElement* root)
		{
			if (!isAvailable())
			{
				return std::string();
			}
			IUIAutomationElement* searchRoot = nullptr;
			IUIAutomationElement* desktop = nullptr;
			if (!resolveSearchRoot(root, &searchRoot, &desktop))
			{
				return std::string();
			}
			IUIAutomationTreeWalker* walker = nullptr;
			g_automation->get_ControlViewWalker(&walker);
			std::string out;
			if (walker)
			{
				dumpInto(walker, searchRoot, 0, out);
				walker->Release();
			}
			if (desktop)
			{
				desktop->Release();
			}
			return out;
		}

		namespace
		{
			// UTF-8 -> BSTR, for ValuePattern::SetValue(). Caller must SysFreeString() it.
			BSTR utf8ToBstr(const std::string& value)
			{
				const int wideLen = MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, nullptr, 0);
				std::wstring wide(wideLen > 0 ? wideLen - 1 : 0, L'\0');
				if (wideLen > 1)
				{
					MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, &wide[0], wideLen);
				}
				return SysAllocString(wide.c_str());
			}

			// Shared by clickAt() and setValue()'s pattern-less fallback: reads the element's
			// BoundingRectangle and injects a real left-click at its center. False if the element has
			// no on-screen bounds (degenerate/all-zero rect).
			bool clickElementCenter(IUIAutomationElement* element)
			{
				if (!element)
				{
					return false;
				}
				RECT rect = {};
				if (FAILED(element->get_CurrentBoundingRectangle(&rect)))
				{
					return false;
				}
				if (rect.left == 0 && rect.top == 0 && rect.right == 0 && rect.bottom == 0)
				{
					return false;
				}
				const int centerX = static_cast<int>((rect.left + rect.right) / 2.0);
				const int centerY = static_cast<int>((rect.top + rect.bottom) / 2.0);
				SetCursorPos(centerX, centerY);
				mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
				mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
				// The injected event arrives through the window system, so it needs to settle before
				// the caller can assert on anything. No waitFor() yet (that's a later task).
				Sleep(150);
				return true;
			}
		}

		bool invoke(const UiaElement& element)
		{
			if (!element.isValid())
			{
				return false;
			}
			IUIAutomationInvokePattern* pattern = nullptr;
			element.get()->GetCurrentPatternAs(UIA_InvokePatternId, IID_IUIAutomationInvokePattern,
				reinterpret_cast<void**>(&pattern));
			if (!pattern)
			{
				return false;
			}
			const HRESULT hr = pattern->Invoke();
			pattern->Release();
			return SUCCEEDED(hr);
		}

		bool setValue(const UiaElement& element, const std::string& text)
		{
			if (!element.isValid())
			{
				return false;
			}
			IUIAutomationValuePattern* pattern = nullptr;
			element.get()->GetCurrentPatternAs(UIA_ValuePatternId, IID_IUIAutomationValuePattern,
				reinterpret_cast<void**>(&pattern));
			if (pattern)
			{
				BSTR bstr = utf8ToBstr(text);
				const HRESULT hr = pattern->SetValue(bstr);
				SysFreeString(bstr);
				pattern->Release();
				return SUCCEEDED(hr);
			}

			// No ValuePattern: click the element to focus it, then inject the text as Unicode
			// keystrokes -- no per-key virtual-key mapping needed this way.
			if (!clickElementCenter(element.get()))
			{
				return false;
			}
			const int wideLen = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
			std::wstring wide(wideLen > 0 ? wideLen - 1 : 0, L'\0');
			if (wideLen > 1)
			{
				MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &wide[0], wideLen);
			}
			std::vector<INPUT> inputs;
			inputs.reserve(wide.size() * 2);
			for (const wchar_t character : wide)
			{
				INPUT down = {};
				down.type = INPUT_KEYBOARD;
				down.ki.wScan = static_cast<WORD>(character);
				down.ki.dwFlags = KEYEVENTF_UNICODE;
				inputs.push_back(down);

				INPUT up = {};
				up.type = INPUT_KEYBOARD;
				up.ki.wScan = static_cast<WORD>(character);
				up.ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
				inputs.push_back(up);
			}
			if (!inputs.empty())
			{
				SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
			}
			return true;
		}

		bool toggle(const UiaElement& element, bool desiredState)
		{
			if (!element.isValid())
			{
				return false;
			}
			IUIAutomationTogglePattern* pattern = nullptr;
			element.get()->GetCurrentPatternAs(UIA_TogglePatternId, IID_IUIAutomationTogglePattern,
				reinterpret_cast<void**>(&pattern));
			if (!pattern)
			{
				return false;
			}
			ToggleState state = ToggleState_Off;
			pattern->get_CurrentToggleState(&state);
			const bool currentlyOn = (state == ToggleState_On);
			HRESULT hr = S_OK;
			if (currentlyOn != desiredState)
			{
				hr = pattern->Toggle();
			}
			pattern->Release();
			return SUCCEEDED(hr);
		}

		bool select(const UiaElement& element)
		{
			if (!element.isValid())
			{
				return false;
			}
			IUIAutomationSelectionItemPattern* pattern = nullptr;
			element.get()->GetCurrentPatternAs(UIA_SelectionItemPatternId,
				IID_IUIAutomationSelectionItemPattern, reinterpret_cast<void**>(&pattern));
			if (!pattern)
			{
				return false;
			}
			const HRESULT hr = pattern->Select();
			pattern->Release();
			return SUCCEEDED(hr);
		}

		bool selectItemByName(const UiaElement& listOrCombo, const std::string& itemName)
		{
			UiaElement item = findElementByName(&listOrCombo, itemName);
			if (!item.isValid())
			{
				return false;
			}
			return select(item);
		}

		bool expand(const UiaElement& element)
		{
			if (!element.isValid())
			{
				return false;
			}
			IUIAutomationExpandCollapsePattern* pattern = nullptr;
			element.get()->GetCurrentPatternAs(UIA_ExpandCollapsePatternId,
				IID_IUIAutomationExpandCollapsePattern, reinterpret_cast<void**>(&pattern));
			if (!pattern)
			{
				return false;
			}
			const HRESULT hr = pattern->Expand();
			pattern->Release();
			return SUCCEEDED(hr);
		}

		bool collapse(const UiaElement& element)
		{
			if (!element.isValid())
			{
				return false;
			}
			IUIAutomationExpandCollapsePattern* pattern = nullptr;
			element.get()->GetCurrentPatternAs(UIA_ExpandCollapsePatternId,
				IID_IUIAutomationExpandCollapsePattern, reinterpret_cast<void**>(&pattern));
			if (!pattern)
			{
				return false;
			}
			const HRESULT hr = pattern->Collapse();
			pattern->Release();
			return SUCCEEDED(hr);
		}

		bool scrollIntoView(const UiaElement& element)
		{
			if (!element.isValid())
			{
				return false;
			}
			IUIAutomationScrollItemPattern* pattern = nullptr;
			element.get()->GetCurrentPatternAs(UIA_ScrollItemPatternId,
				IID_IUIAutomationScrollItemPattern, reinterpret_cast<void**>(&pattern));
			if (!pattern)
			{
				return false;
			}
			const HRESULT hr = pattern->ScrollIntoView();
			pattern->Release();
			return SUCCEEDED(hr);
		}

		bool clickAt(const UiaElement& element)
		{
			if (!element.isValid())
			{
				return false;
			}
			return clickElementCenter(element.get());
		}

		bool waitFor(const std::function<bool()>& predicate, int timeoutMs)
		{
			const DWORD start = GetTickCount();
			DWORD waitMs = 50;
			for (;;)
			{
				if (predicate())
				{
					return true;
				}
				if (GetTickCount() - start >= static_cast<DWORD>(timeoutMs))
				{
					return false;
				}
				Sleep(waitMs);
				waitMs = waitMs < 500 ? waitMs + 50 : waitMs;
			}
		}

		void onNextWindow(const std::string& titleOrClass,
			const std::function<void(UiaElement&)>& action, int timeoutMs)
		{
			// Runs on a detached background thread so the caller can return immediately and go on to
			// perform the blocking action (e.g. a modal dialog) that makes the window appear; the
			// callback itself also executes on that background thread, not the caller's.
			std::thread([titleOrClass, action, timeoutMs]()
				{
					UiaElement window = findWindow(titleOrClass, timeoutMs);
					if (window.isValid())
					{
						action(window);
					}
				}).detach();
		}

		bool closeWindow(const UiaElement& element)
		{
			if (!element.isValid())
			{
				return false;
			}
			IUIAutomationWindowPattern* pattern = nullptr;
			element.get()->GetCurrentPatternAs(UIA_WindowPatternId, IID_IUIAutomationWindowPattern,
				reinterpret_cast<void**>(&pattern));
			if (!pattern)
			{
				return false;
			}
			const HRESULT hr = pattern->Close();
			pattern->Release();
			return SUCCEEDED(hr);
		}

		bool saveScreenshot(const UiaElement& element, const std::string& filePath)
		{
			if (!element.isValid())
			{
				return false;
			}
			RECT rect = {};
			if (FAILED(element.get()->get_CurrentBoundingRectangle(&rect)))
			{
				return false;
			}
			const int width = rect.right - rect.left;
			const int height = rect.bottom - rect.top;
			if (width <= 0 || height <= 0)
			{
				return false;
			}

			HDC screenDC = GetDC(nullptr);
			HDC memDC = screenDC ? CreateCompatibleDC(screenDC) : nullptr;
			HBITMAP bitmap = memDC ? CreateCompatibleBitmap(screenDC, width, height) : nullptr;
			HGDIOBJ oldBitmap = bitmap ? SelectObject(memDC, bitmap) : nullptr;

			bool ok = false;
			if (screenDC && memDC && bitmap)
			{
				ok = BitBlt(memDC, 0, 0, width, height, screenDC, rect.left, rect.top, SRCCOPY) != FALSE;
			}

			if (ok)
			{
				BITMAPINFOHEADER infoHeader = {};
				infoHeader.biSize = sizeof(BITMAPINFOHEADER);
				infoHeader.biWidth = width;
				infoHeader.biHeight = height; // positive: bottom-up, BMP's native row order
				infoHeader.biPlanes = 1;
				infoHeader.biBitCount = 32;
				infoHeader.biCompression = BI_RGB;

				const DWORD pixelDataSize = static_cast<DWORD>(width) * static_cast<DWORD>(height) * 4;
				std::vector<unsigned char> pixels(pixelDataSize);
				BITMAPINFO bmi = {};
				bmi.bmiHeader = infoHeader;
				ok = GetDIBits(memDC, bitmap, 0, height, pixels.data(), &bmi, DIB_RGB_COLORS) != 0;

				if (ok)
				{
					BITMAPFILEHEADER fileHeader = {};
					fileHeader.bfType = 0x4D42; // 'BM'
					fileHeader.bfSize = static_cast<DWORD>(sizeof(BITMAPFILEHEADER) +
						sizeof(BITMAPINFOHEADER) + pixelDataSize);
					fileHeader.bfOffBits =
						static_cast<DWORD>(sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER));

					HANDLE file = CreateFileA(filePath.c_str(), GENERIC_WRITE, 0, nullptr,
						CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
					if (file == INVALID_HANDLE_VALUE)
					{
						ok = false;
					}
					else
					{
						DWORD written = 0;
						ok = WriteFile(file, &fileHeader, sizeof(fileHeader), &written, nullptr) != FALSE;
						ok = ok && WriteFile(file, &infoHeader, sizeof(infoHeader), &written, nullptr) != FALSE;
						ok = ok && WriteFile(file, pixels.data(), pixelDataSize, &written, nullptr) != FALSE;
						CloseHandle(file);
					}
				}
			}

			if (oldBitmap)
			{
				SelectObject(memDC, oldBitmap);
			}
			if (bitmap)
			{
				DeleteObject(bitmap);
			}
			if (memDC)
			{
				DeleteDC(memDC);
			}
			if (screenDC)
			{
				ReleaseDC(nullptr, screenDC);
			}
			return ok;
		}
	}
}

#endif // UNITTEST_UIA_ENABLED
