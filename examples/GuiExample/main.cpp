// GUI testing example for the UnitTest library.
//
// The same test twice:
//   1. WATCH MODE (default) — a real window opens and the test drives it slowly enough to follow.
//      Each step marks the widget it is about to touch, text appears letter by letter, and the run
//      narrates itself. This is the mode for developing a test or showing someone what it does.
//   2. CI MODE (`--fast`) — identical assertions, no delay, no markers, no narration. Windows flash
//      up and vanish in milliseconds.
//
// The only difference is one call: UnitTest::Gui::setStepDelay().
//
// Everything is addressed by objectName or by the text the user reads, and every position is
// resolved from the widget at run time — so a re-layout does not break a single line below.
#include "UnitTest.h"
#include "UnitTest_Gui.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include <iostream>

namespace
{
	// A stand-in for whatever screen a real project would test: an order form with the widget kinds
	// that actually turn up — text, number, choice, list, toggle, table, buttons.
	class OrderWindow : public QWidget
	{
	public:
		QLineEdit* part = nullptr;
		QSpinBox* quantity = nullptr;
		QComboBox* supplier = nullptr;
		QCheckBox* urgent = nullptr;
		QListWidget* basket = nullptr;
		QTableWidget* stock = nullptr;
		QPushButton* addButton = nullptr;
		QPushButton* clearButton = nullptr;
		QLabel* total = nullptr;

		OrderWindow()
		{
			setObjectName("orderWindow");
			setWindowTitle("UnitTest GUI example - order form");

			QVBoxLayout* layout = new QVBoxLayout(this);

			QGroupBox* form = new QGroupBox("New order line", this);
			QFormLayout* formLayout = new QFormLayout(form);
			part = new QLineEdit(form);
			part->setObjectName("partEdit");
			part->setPlaceholderText("Manufacturer part number");
			quantity = new QSpinBox(form);
			quantity->setObjectName("quantitySpin");
			quantity->setRange(0, 10000);
			supplier = new QComboBox(form);
			supplier->setObjectName("supplierCombo");
			supplier->addItems({ "Mouser", "Digi-Key", "Farnell" });
			urgent = new QCheckBox("Urgent", form);
			urgent->setObjectName("urgentBox");
			formLayout->addRow("Part", part);
			formLayout->addRow("Quantity", quantity);
			formLayout->addRow("Supplier", supplier);
			formLayout->addRow(QString(), urgent);
			layout->addWidget(form);

			stock = new QTableWidget(3, 2, this);
			stock->setObjectName("stockTable");
			stock->setSelectionBehavior(QAbstractItemView::SelectRows);
			stock->setHorizontalHeaderLabels({ "Part", "In stock" });
			const char* names[] = { "1N914BWS", "MBRS330T3G", "2N7002-7-F" };
			const char* counts[] = { "500", "100", "493" };
			for (int row = 0; row < 3; ++row)
			{
				stock->setItem(row, 0, new QTableWidgetItem(QString::fromLatin1(names[row])));
				stock->setItem(row, 1, new QTableWidgetItem(QString::fromLatin1(counts[row])));
			}
			layout->addWidget(stock);

			basket = new QListWidget(this);
			basket->setObjectName("basketList");
			layout->addWidget(basket);

			total = new QLabel("Nothing ordered yet.", this);
			total->setObjectName("totalLabel");
			layout->addWidget(total);

			QHBoxLayout* buttons = new QHBoxLayout();
			addButton = new QPushButton("Add to order", this);
			addButton->setObjectName("addButton");
			clearButton = new QPushButton("Clear", this);
			clearButton->setObjectName("clearButton");
			buttons->addWidget(addButton);
			buttons->addWidget(clearButton);
			layout->addLayout(buttons);

			connect(addButton, &QPushButton::clicked, this, &OrderWindow::addLine);
			connect(clearButton, &QPushButton::clicked, this, &OrderWindow::clearBasket);
			connect(stock, &QTableWidget::itemSelectionChanged, this, &OrderWindow::takeSelectedPart);

			resize(460, 560);
		}

		int orderedTotal() const
		{
			int sum = 0;
			for (int index = 0; index < basket->count(); ++index)
			{
				sum += basket->item(index)->data(Qt::UserRole).toInt();
			}
			return sum;
		}

	private:
		void addLine()
		{
			if (part->text().isEmpty() || quantity->value() <= 0)
			{
				QMessageBox::warning(this, "Incomplete", "Pick a part and a quantity first.");
				return;
			}
			QString text = QString("%1 x %2 (%3)")
				.arg(quantity->value()).arg(part->text()).arg(supplier->currentText());
			if (urgent->isChecked())
			{
				text += " - URGENT";
			}
			QListWidgetItem* item = new QListWidgetItem(text, basket);
			item->setData(Qt::UserRole, quantity->value());
			total->setText(QString("%1 part(s) on this order.").arg(orderedTotal()));
			part->clear();
			quantity->setValue(0);
		}

		void clearBasket()
		{
			if (basket->count() == 0)
			{
				return;
			}
			const int answer = QMessageBox::question(this, "Clear order",
				"Discard every line on this order?", QMessageBox::Yes | QMessageBox::No);
			if (answer == QMessageBox::Yes)
			{
				basket->clear();
				total->setText("Nothing ordered yet.");
			}
		}

		void takeSelectedPart()
		{
			const int row = stock->currentRow();
			if (row >= 0 && stock->item(row, 0))
			{
				part->setText(stock->item(row, 0)->text());
			}
		}
	};
}

// The test itself. Not one line of it knows whether it is running in watch mode or in CI.
class TST_OrderForm : public UnitTest::Test
{
	TEST_CLASS(TST_OrderForm)
public:
	TST_OrderForm()
		: Test("TST_OrderForm")
	{
		ADD_TEST(TST_OrderForm::fillingTheFormAddsAnOrderLine);
		ADD_TEST(TST_OrderForm::pickingAStockRowPrefillsThePart);
		ADD_TEST(TST_OrderForm::incompleteLineIsRefusedWithAMessage);
		ADD_TEST(TST_OrderForm::clearingAsksFirstAndTheAnswerIsObeyed);
	}

private:

	TEST_FUNCTION(fillingTheFormAddsAnOrderLine)
	{
		TEST_START;

		OrderWindow window;
		TEST_ASSERT(UnitTest::Gui::showAndWait(&window));

		UnitTest::Gui::narrate("Filling in an order line the way a user would");
		TEST_ASSERT(UnitTest::Gui::type(UnitTest::Gui::find<QLineEdit>("partEdit", &window), "LM358DR"));
		TEST_ASSERT(UnitTest::Gui::setSpinValue(UnitTest::Gui::find<QSpinBox>("quantitySpin", &window), 25));
		TEST_ASSERT(UnitTest::Gui::selectComboText(
			UnitTest::Gui::find<QComboBox>("supplierCombo", &window), "Digi-Key"));
		TEST_ASSERT(UnitTest::Gui::setChecked(
			UnitTest::Gui::find<QCheckBox>("urgentBox", &window), true));

		UnitTest::Gui::narrate("Adding it to the order");
		TEST_ASSERT(UnitTest::Gui::click(UnitTest::Gui::find<QPushButton>("addButton", &window)));

		QListWidget* basket = UnitTest::Gui::find<QListWidget>("basketList", &window);
		TEST_COMPARE(basket->count(), 1);
		TEST_ASSERT_M(basket->item(0)->text().contains("25 x LM358DR (Digi-Key)"),
			"the order line does not read back what was typed: "
			+ basket->item(0)->text().toStdString());
		TEST_ASSERT_M(basket->item(0)->text().contains("URGENT"), "the urgent flag was lost");

		// The form resets itself, which is a claim worth checking rather than assuming.
		TEST_COMPARE(UnitTest::Gui::find<QLineEdit>("partEdit", &window)->text(), QString());
		TEST_COMPARE(UnitTest::Gui::find<QLabel>("totalLabel", &window)->text(),
			QString("25 part(s) on this order."));
	}

	TEST_FUNCTION(pickingAStockRowPrefillsThePart)
	{
		TEST_START;

		OrderWindow window;
		TEST_ASSERT(UnitTest::Gui::showAndWait(&window));

		QTableWidget* stock = UnitTest::Gui::find<QTableWidget>("stockTable", &window);
		TEST_COMPARE(UnitTest::Gui::rowCount(stock), 3);

		// By what is on screen, never by a row index nobody can see.
		UnitTest::Gui::narrate("Picking MBRS330T3G out of the stock table");
		TEST_ASSERT(UnitTest::Gui::clickRowWithText(stock, "MBRS330T3G"));
		TEST_COMPARE(UnitTest::Gui::find<QLineEdit>("partEdit", &window)->text(),
			QString("MBRS330T3G"));

		UnitTest::Gui::narrate("And the row below it");
		TEST_ASSERT(UnitTest::Gui::clickRowWithText(stock, "2N7002-7-F"));
		TEST_COMPARE(UnitTest::Gui::find<QLineEdit>("partEdit", &window)->text(),
			QString("2N7002-7-F"));
		TEST_COMPARE(UnitTest::Gui::cellText(stock, 2, 1), QString("493"));
	}

	TEST_FUNCTION(incompleteLineIsRefusedWithAMessage)
	{
		TEST_START;

		OrderWindow window;
		TEST_ASSERT(UnitTest::Gui::showAndWait(&window));

		// The message box blocks on exec(), so what to do about it is registered beforehand.
		UnitTest::Gui::narrate("Adding an empty line - the app should object");
		UnitTest::Gui::onNextMessageBox("OK");
		TEST_ASSERT(UnitTest::Gui::click(UnitTest::Gui::find<QPushButton>("addButton", &window)));

		TEST_COMPARE(UnitTest::Gui::find<QListWidget>("basketList", &window)->count(), 0);
	}

	TEST_FUNCTION(clearingAsksFirstAndTheAnswerIsObeyed)
	{
		TEST_START;

		OrderWindow window;
		TEST_ASSERT(UnitTest::Gui::showAndWait(&window));

		UnitTest::Gui::narrate("Putting two lines on the order");
		for (int line = 0; line < 2; ++line)
		{
			TEST_ASSERT(UnitTest::Gui::clearAndType(
				UnitTest::Gui::find<QLineEdit>("partEdit", &window), line == 0 ? "1N914BWS" : "MBRS330T3G"));
			TEST_ASSERT(UnitTest::Gui::setSpinValue(
				UnitTest::Gui::find<QSpinBox>("quantitySpin", &window), 10 * (line + 1)));
			TEST_ASSERT(UnitTest::Gui::click(UnitTest::Gui::find<QPushButton>("addButton", &window)));
		}
		QListWidget* basket = UnitTest::Gui::find<QListWidget>("basketList", &window);
		TEST_COMPARE(basket->count(), 2);
		TEST_COMPARE(window.orderedTotal(), 30);

		// Answer No: the confirmation has to be able to save the data, not just decorate the click.
		UnitTest::Gui::narrate("Clearing, but answering No");
		UnitTest::Gui::onNextMessageBox("&No");
		TEST_ASSERT(UnitTest::Gui::click(UnitTest::Gui::find<QPushButton>("clearButton", &window)));
		TEST_COMPARE(basket->count(), 2);

		UnitTest::Gui::narrate("Clearing again, this time answering Yes");
		UnitTest::Gui::onNextMessageBox("&Yes");
		TEST_ASSERT(UnitTest::Gui::click(UnitTest::Gui::find<QPushButton>("clearButton", &window)));
		TEST_COMPARE(basket->count(), 0);
		TEST_COMPARE(UnitTest::Gui::find<QLabel>("totalLabel", &window)->text(),
			QString("Nothing ordered yet."));
	}
};

TEST_INSTANTIATE(TST_OrderForm);

int main(int argc, char* argv[])
{
	QApplication application(argc, argv);

	bool fast = false;
	for (int index = 1; index < argc; ++index)
	{
		fast = fast || QString::fromLocal8Bit(argv[index]) == "--fast";
	}

	if (fast)
	{
		std::cout << "Running GUI tests at full speed (CI mode).\n\n";
	}
	else
	{
		// The whole point of watch mode: one call, and the same test becomes something you can see.
		UnitTest::Gui::setStepDelay(650);
		UnitTest::Gui::setHighlightEnabled(true);
		std::cout << "Running GUI tests in WATCH mode - a window will open and drive itself.\n"
			<< "The orange marker shows what is about to be clicked or typed into.\n"
			<< "Pass --fast for the same tests without the delays.\n\n";
	}

	UnitTest::Test::TestResults results;
	UnitTest::Test::runAllTests(results);
	UnitTest::Test::printResults(results);

	return results.getSuccess() ? 0 : 1;
}
