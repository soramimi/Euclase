#include "ApplicationGlobal.h"
#include "FilterDialog.h"
#include "ImageViewWidget.h"
#include "MyApplication.h"
#include "RoundBrushGenerator.h"
#include <QClipboard>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>
#include <cassert>

static void waitFor(const std::function<bool()> &ready)
{
	assert(QTest::qWaitFor(ready, 10000));
}

int main(int argc, char **argv)
{
	ApplicationGlobal state;
	global = &state;
	MyApplication app(argc, argv);
	QTemporaryDir dir;
	assert(dir.isValid());
	state.config_file_path = dir.filePath("test.ini");
	const auto path = dir.filePath("test.png");
	QImage source(512, 256, QImage::Format_RGBA8888);
	source.fill(Qt::white);
	assert(source.save(path));

	MainWindow window;
	window.resize(1100, 720);
	window.show();
	auto *view = window.findChild<ImageViewWidget *>();
	assert(view);
	window.openFile(path);
	view->scale100();
	view->setFocus();
	waitFor([&] { return view->hasFocus(); });
	auto pos = [&](int x) { return view->mapToViewportFromCanvas({double(x), 128}).toPoint(); };
	auto color = [&](int x) { return view->grab().toImage().pixelColor(pos(x)); };
	auto masked = [&](int x) {
		const auto c = color(x);
		return c.red() > 245 && c.green() < 210 && c.blue() < 210;
	};
	auto toggle = [&] { QTest::keyClick(view, Qt::Key_Q); };
	auto drag = [&](int from, int to, bool testModeSwitch = false) {
		QCursor::setPos(view->mapToGlobal(pos(from)));
		QTest::mousePress(view, Qt::LeftButton, {}, pos(from));
		for (int i = 1; i <= 8; ++i) {
			const auto at = pos(from + (to - from) * i / 8);
			QCursor::setPos(view->mapToGlobal(at));
			QTest::mouseMove(view, at);
			QTest::qWait(5);
		}
		if (testModeSwitch) {
			toggle();
			assert(window.isQuickMask());
			view->requestRendering({});
			waitFor([&] { return color(256) == Qt::white && masked(128); });
		}
		QTest::mouseRelease(view, Qt::LeftButton, {}, pos(to));
	};
	auto action = [&](const char *slot) { assert(QMetaObject::invokeMethod(&window, slot)); };
	auto blur = [&] {
		action("on_action_filter_blur_triggered");
		auto *dialog = window.findChild<FilterDialog *>();
		assert(dialog);
		auto *ok = dialog->findChild<QPushButton *>("pushButton_ok");
		assert(ok);
		waitFor([&] { return ok->isEnabled(); });
		return dialog;
	};

	waitFor([&] { return color(256) == Qt::white; });
	toggle();
	waitFor([&] { return masked(256); });
	QTest::keyClick(view, Qt::Key_B);
	window.setCurrentColor(Qt::white);
	window.setCurrentBrush({24, 0});
	drag(220, 292, true);
	toggle();
	waitFor([&] { return color(128) == Qt::white; });
	assert(window.renderSelection({256, 128, 1, 1}, nullptr).data()[0] == 255);
	assert(window.renderSelection({128, 128, 1, 1}, nullptr).data()[0] == 0);
	assert(window.selectionRect().contains(256, 128));
	action("on_action_edit_copy_triggered");
	assert(app.clipboard()->image().size() == window.selectionRect().size());
	assert(color(256) == Qt::white);

	// Ordinary painting must be clipped by the mask after leaving quick mask.
	window.setCurrentColor(Qt::black);
	drag(180, 330);
	waitFor([&] { return color(256) == Qt::black && color(190) == Qt::white; });
	for (bool apply : {false, true}) {
		auto *dialog = blur();
		waitFor([&] { return color(256).red() > 0; });
		dialog->done(apply ? QDialog::Accepted : QDialog::Rejected);
		waitFor([&] { return (color(256).red() > 0) == apply; });
		assert(color(190) == Qt::white);
	}
	toggle();
	window.changeTool(tool::BrushTool::Eraser());
	window.setCurrentBrush({50, 0});
	drag(200, 310);
	waitFor([&] { return masked(128); });
	toggle();
	assert(window.selectionRect().isEmpty());
	// A fully erased selection must not block ordinary brush or eraser strokes.
	drag(170, 210);
	waitFor([&] { return color(190).red() == 192 || color(190) == Qt::white; });
	auto original = window.renderToImage(euclase::Format_F32_RGBA, {190, 128, 1, 1}, {}, nullptr).toHost();
	assert(original && reinterpret_cast<const euclase::Float32RGBA *>(original.data())->a == 0);
	toggle();
	window.changeTool(tool::BrushTool());
	window.setCurrentColor(Qt::white);
	window.setCurrentBrush({24, 0});
	drag(230, 280);
	// A filter supplies F32 RGBA instead of the brush's F16 RGBA.
	auto *dialog = blur();
	dialog->done(QDialog::Accepted);
	toggle();
	auto blurred = window.renderSelection({256, 128, 1, 1}, nullptr);
	assert(blurred && blurred.data()[0] > 0 && blurred.data()[0] < 255);
	toggle();
	window.openFile(path);
	assert(!window.isQuickMask() && window.selectionRect().isEmpty());
	waitFor([&] { return color(128) == Qt::white && color(256) == Qt::white; });
	window.close();
}
