#include "ApplicationGlobal.h"
#include "MainWindow.h"
#include "MyToolButton.h"

#include <QAction>
#include <QFrame>
#include <QLayout>
#include <QPointer>
#include <QTemporaryDir>
#include <QtTest/QTest>

class ToolSelectionTest : public QObject {
	Q_OBJECT

	QTemporaryDir dir;
	ApplicationGlobal app;
	MainWindow *window = nullptr;
	QLayout *mainBar = nullptr;
	QLayout *properties = nullptr;
	QAction *brush = nullptr;
	QAction *bounds = nullptr;
	QAction *scroll = nullptr;

	// Only inspect live layout items. Retired buttons may await DeferredDelete.
	static MyToolButton *button(QLayout *bar, const QString &name)
	{
		for (int i = 0; i < bar->count(); ++i) {
			auto *b = qobject_cast<MyToolButton *>(bar->itemAt(i)->widget());
			if (b && b->toolTip() == name) return b;
		}
		return nullptr;
	}

	static QStringList checked(QLayout *bar)
	{
		QStringList result;
		for (int i = 0; i < bar->count(); ++i) {
			auto *b = qobject_cast<MyToolButton *>(bar->itemAt(i)->widget());
			if (b && b->isChecked()) result.append(b->toolTip());
		}
		return result;
	}

private slots:
	void initTestCase()
	{
		QVERIFY(dir.isValid());
		app.config_file_path = dir.filePath("test.ini");
		global = &app;
		qRegisterMetaType<SelectionOutline>("SelectionOutline");
		qRegisterMetaType<MainTool>("MainTool");
	}

	void cleanupTestCase()
	{
		global = nullptr;
	}

	void init()
	{
		window = new MainWindow;
		auto *mainFrame = window->findChild<QFrame *>("main_tool_bar_frame");
		auto *propertyFrame = window->findChild<QFrame *>("property_bar_frame");
		QVERIFY(mainFrame && propertyFrame);
		mainBar = mainFrame->layout();
		properties = propertyFrame->layout();
		QVERIFY(mainBar && properties);
		brush = window->findChild<QAction *>("action_tool_brush");
		bounds = window->findChild<QAction *>("action_tool_bounds");
		scroll = window->findChild<QAction *>("action_tool_scroll");
		QVERIFY(brush && bounds && scroll);
	}

	void cleanup()
	{
		delete window;
		window = nullptr;
	}

	void startup()
	{
		QVERIFY(std::holds_alternative<tool::ScrollTool>(window->currentTool()));
		QCOMPARE(checked(mainBar), QStringList{"Scroll"});
		QCOMPARE(properties->count(), 0);
		auto *hand = button(mainBar, "Scroll");
		QVERIFY(hand);
		hand->click();
		QCOMPARE(checked(mainBar), QStringList{"Scroll"});
	}

	void brushAndEraser()
	{
		brush->trigger();
		QCOMPARE(properties->count(), 2);
		QCOMPARE(checked(mainBar), QStringList{"Brush"});
		QCOMPARE(checked(properties), QStringList{"Brush"});
		QPointer<MyToolButton> eraser = button(properties, "Eraser");
		QVERIFY(eraser);
		eraser->click();
		QVERIFY(std::holds_alternative<tool::BrushTool>(window->currentTool()));
		QVERIFY(std::get<tool::BrushTool>(window->currentTool()).isEraser());
		QCOMPARE(checked(mainBar), QStringList{"Brush"});
		QCOMPARE(checked(properties), QStringList{"Eraser"});
		QVERIFY(eraser);
		QCOMPARE(button(properties, "Eraser"), eraser.data());
		eraser->click();
		QCOMPARE(checked(properties), QStringList{"Eraser"});
		brush->trigger();
		QCOMPARE(checked(properties), QStringList{"Brush"});
	}

	void boundsShape()
	{
		bounds->trigger();
		QCOMPARE(checked(mainBar), QStringList{"Bounds"});
		QCOMPARE(checked(properties), QStringList{"Ellipse"});
		auto *rectangle = button(properties, "Rectangle");
		QVERIFY(rectangle);
		rectangle->click();
		QVERIFY(std::holds_alternative<tool::BoundsTool>(window->currentTool()));
		QVERIFY(std::holds_alternative<Bounds::Rectangle>(
			std::get<tool::BoundsTool>(window->currentTool()).bounds_type));
		QVERIFY(std::holds_alternative<Bounds::Rectangle>(window->boundsType()));
		QCOMPARE(checked(properties), QStringList{"Rectangle"});
		auto *ellipse = button(properties, "Ellipse");
		QVERIFY(ellipse);
		ellipse->click();
		QVERIFY(std::holds_alternative<Bounds::Ellipse>(window->boundsType()));
		QCOMPARE(checked(properties), QStringList{"Ellipse"});
		QCOMPARE(checked(mainBar), QStringList{"Bounds"});
	}

	void rejectChangesDuringStroke()
	{
		QImage image(128, 128, QImage::Format_RGBA8888);
		image.fill(Qt::white);
		const QString path = dir.filePath("stroke.png");
		QVERIFY(image.save(path));
		window->openFile(path);
		QCOMPARE(window->canvasSize(), image.size());
		brush->trigger();
		auto *hand = button(mainBar, "Scroll");
		auto *paint = button(mainBar, "Brush");
		QPointer<MyToolButton> eraser = button(properties, "Eraser");
		QVERIFY(hand && paint && eraser);

		window->onPenDown(64, 64);
		paint->click();
		QCOMPARE(checked(mainBar), QStringList{"Brush"});
		hand->click();
		QCOMPARE(checked(mainBar), QStringList{"Brush"});
		QVERIFY(eraser);
		QCOMPARE(button(properties, "Eraser"), eraser.data());
		eraser->click();
		QCOMPARE(checked(properties), QStringList{"Brush"});
		bounds->trigger();
		QVERIFY(std::holds_alternative<tool::BrushTool>(window->currentTool()));
		QVERIFY(!std::get<tool::BrushTool>(window->currentTool()).isEraser());
		QCOMPARE(checked(mainBar), QStringList{"Brush"});
		QCOMPARE(checked(properties), QStringList{"Brush"});
		window->onPenUp(64, 64);

		QVERIFY(eraser);
		eraser->click();
		QCOMPARE(checked(properties), QStringList{"Eraser"});
		hand->click();
		QVERIFY(std::holds_alternative<tool::ScrollTool>(window->currentTool()));
		QCOMPARE(checked(mainBar), QStringList{"Scroll"});
		QCOMPARE(properties->count(), 0);
	}

	void retirePropertyButtons()
	{
		window->show();
		for (int i = 0; i < 10; ++i) {
			brush->trigger();
			QCoreApplication::processEvents();
			QPointer<MyToolButton> old = button(properties, "Brush");
			QVERIFY(old && old->isVisible());
			bounds->trigger();
			QVERIFY(old && old->isHidden() && !old->isEnabled());
			QCOMPARE(properties->count(), 2);
			scroll->trigger();
			QCOMPARE(properties->count(), 0);
			QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
			QVERIFY(old.isNull());
			QVERIFY(properties->parentWidget()->findChildren<MyToolButton *>().isEmpty());
		}
	}
};

QTEST_MAIN(ToolSelectionTest)
#include "tst_toolselection.moc"
