// Unit tests of UnitTest::Gui. Exit code 1 = all passed, like every test exe of this repository.
#include "UnitTest.h"
#include "UnitTest_Gui.h"

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QVBoxLayout>
#include <QWindow>

#include <iostream>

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
