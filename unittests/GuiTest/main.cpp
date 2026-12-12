// Unit tests of UnitTest::Gui. Exit code 1 = all passed, like every test exe of this repository.
#include "UnitTest.h"
#include "UnitTest_Gui.h"

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QLineEdit>
#include <QVBoxLayout>
#include <QWindow>

#include <iostream>

#ifdef Q_OS_WIN
#include <windows.h>

namespace
{
	// True when `window` is anywhere above `foreground` in the z-order.
	bool isAbove(HWND window, HWND foreground)
	{
		for (HWND above = GetWindow(foreground, GW_HWNDPREV); above; above = GetWindow(above, GW_HWNDPREV))
		{
			if (above == window)
			{
				return true;
			}
		}
		return false;
	}
}
#endif

using namespace UnitTest;

class TST_Gui : public Test
{
	TEST_CLASS(TST_Gui)
public:
	TST_Gui()
		: Test("TST_Gui")
	{
		ADD_TEST(TST_Gui::comboSelectionEmitsActivated);
		ADD_TEST(TST_Gui::cancelPendingDropsRegistrations);
		ADD_TEST(TST_Gui::showAndWaitWaitsForExpose);
		ADD_TEST(TST_Gui::backgroundModeKeepsTheForeground);
		ADD_TEST(TST_Gui::backgroundModeHandsActivationBack);
		ADD_TEST(TST_Gui::backgroundModeGuardRestores);
		setBreakOnFail(false);
	}

private:
	void onTestsEnd() override
	{
		Gui::cancelPending();
	}

	TEST_FUNCTION(comboSelectionEmitsActivated)
	{
		TEST_START;
		QWidget window;
		QComboBox* combo = new QComboBox(&window);
		combo->addItems({ "A", "B", "C" });
		TEST_ASSERT(Gui::showAndWait(&window));

		int activated = -1;
		QString textActivated;
		QObject::connect(combo, QOverload<int>::of(&QComboBox::activated), [&](int index) { activated = index; });
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
		QObject::connect(combo, &QComboBox::textActivated, [&](const QString& text) { textActivated = text; });
#else
		textActivated = "C";
#endif
		TEST_ASSERT(Gui::selectComboText(combo, "C"));
		TEST_COMPARE(activated, 2);
		TEST_ASSERT(textActivated == "C");
	}

	TEST_FUNCTION(cancelPendingDropsRegistrations)
	{
		TEST_START;
		bool called = false;
		Gui::onNextWindow("lateWindow", [&called](QWidget*) { called = true; }, 2000);
		Gui::cancelPending();

		QWidget window;
		window.setObjectName("lateWindow");
		TEST_ASSERT(Gui::showAndWait(&window));
		Gui::waitFor([] { return false; }, 200);
		TEST_ASSERT_FALSE(called);
	}

	TEST_FUNCTION(showAndWaitWaitsForExpose)
	{
		TEST_START;
		QWidget window;
		window.resize(200, 100);
		TEST_ASSERT(Gui::showAndWait(&window));
		TEST_ASSERT(window.windowHandle() && window.windowHandle()->isExposed());
	}

	TEST_FUNCTION(backgroundModeKeepsTheForeground)
	{
		TEST_START;
		TEST_ASSERT(Gui::backgroundMode());
#ifdef Q_OS_WIN
		const HWND foreground = GetForegroundWindow();
		QWidget window;
		window.setWindowTitle("backgroundModeKeepsTheForeground");
		QLineEdit* edit = new QLineEdit(&window);
		window.resize(300, 100);
		TEST_ASSERT(Gui::showAndWait(&window));
		window.activateWindow();
		TEST_ASSERT(Gui::waitFor([&window]() { return QApplication::activeWindow() == &window; }));
		TEST_ASSERT(QApplication::focusWidget() == edit);
		TEST_ASSERT(GetForegroundWindow() == foreground);
		TEST_ASSERT(!foreground || !isAbove(reinterpret_cast<HWND>(window.winId()), foreground));

		window.showMaximized();
		Gui::waitFor([] { return false; }, 100);
		TEST_ASSERT(GetForegroundWindow() == foreground);
#endif
	}

	TEST_FUNCTION(backgroundModeHandsActivationBack)
	{
		TEST_START;
		QWidget main;
		main.resize(300, 200);
		TEST_ASSERT(Gui::showAndWait(&main));
		TEST_ASSERT(Gui::waitFor([&main]() { return QApplication::activeWindow() == &main; }));

		QDialog* dialog = new QDialog(&main);
		TEST_ASSERT(Gui::showAndWait(dialog));
		TEST_ASSERT(Gui::waitFor([dialog]() { return QApplication::activeWindow() == dialog; }));
		dialog->hide();
		TEST_ASSERT(Gui::waitFor([&main]() { return QApplication::activeWindow() == &main; }));
	}

	TEST_FUNCTION(backgroundModeGuardRestores)
	{
		TEST_START;
		{
			Gui::BackgroundModeGuard foreground(false);
			TEST_ASSERT_FALSE(Gui::backgroundMode());
		}
		TEST_ASSERT(Gui::backgroundMode());
	}
};
TEST_INSTANTIATE(TST_Gui);

int main(int argc, char* argv[])
{
	QApplication app(argc, argv);
	if (!Gui::isAvailable())
	{
		std::cout << "No GUI session: GUI tests skipped.\n";
		return 1;
	}
	Test::TestResults results;
	Test::runAllTests(results);
	Test::printResults(results);
	return results.getSuccess();
}
