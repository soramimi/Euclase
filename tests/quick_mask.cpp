// CPU regression cases. Build and run instructions are in PLAN.md.
#include "Canvas.h"

#include <cassert>
#include <cmath>
#include <cstring>

using namespace euclase;
using Mode = Canvas::BlendMode;
using Operation = Canvas::SelectionOperation;

static void formats()
{
	Image bytes(256, 2, Format_U8_Grayscale);
	assert(bytes);
	for (int x = 0; x < 256; ++x) bytes.scanLine(1)[x] = x;
	auto half = bytes.convertToFormat(Format_F16_Grayscale);
	assert(half && half.bytesPerLine() == 512);
	auto *row = reinterpret_cast<Float16Gray *>(half.scanLine(0));
	for (int i = 0; i < 256; ++i) assert(float(row[i].v) == 0);
	row[0].v = NAN;
	row[1].v = -1;
	row[2].v = 2;
	auto result = half.convertToFormat(Format_U8_Grayscale);
	assert(result && !memcmp(bytes.scanLine(1), result.scanLine(1), 256));
	assert(result.data()[0] == 0 && result.data()[1] == 0 && result.data()[2] == 255);
	assert(half.fill(k::white) && float(row[255].v) == 1);
	assert(half.fill(k::transparent) && float(row[255].v) == 0);
	for (unsigned i = 0; i <= 0xffff; ++i) {
		if (!fp16_is_nan(i)) assert(fp32_to_fp16(fp16_to_fp32(i)) == i);
	}
	assert(fp16_to_fp32(1) == 0x1p-24f);
}

static Canvas::Layer brush(QRect r, float gray, float alpha)
{
	Image image(r.width(), r.height(), Format_F16_RGBA);
	assert(image);
	for (int y = 0; y < r.height(); ++y) {
		auto *row = reinterpret_cast<Float16RGBA *>(image.scanLine(y));
		std::fill_n(row, r.width(), Float16RGBA(gray, gray, gray, alpha));
	}
	Canvas::Layer layer;
	layer.setImage(r.topLeft(), image);
	return layer;
}

static Image stroke(Canvas &canvas, QRect r, float gray, float alpha, Mode mode = Mode::Normal)
{
	auto *layer = canvas.current_layer();
	layer->setAlternateOption(mode);
	assert(canvas.paintToCurrentAlternate(brush(r, gray, alpha), {}, nullptr));
	assert(layer->format_ == Format_F16_Grayscale);
	for (const auto &tile : layer->alternate_panels) assert(tile.format() == Format_F16_RGBA);
	Canvas::RenderOption opt;
	opt.blend_mode = mode;
	opt.use_mask = !canvas.selection_layer()->primary_panels.empty();
	auto render = [&](Canvas::ActivePanel active) {
		return canvas.renderToPanel(Canvas::QuickMask, Format_F16_Grayscale, r, {}, active, opt, nullptr).image();
	};
	auto preview = render(Canvas::AlternateLayer);
	assert(preview && layer->finishAlternatePanels(true, canvas.selection_layer(), opt));
	auto applied = render(Canvas::PrimaryLayer);
	assert(applied && !memcmp(preview.data(), applied.data(), size_t(r.height()) * applied.bytesPerLine()));
	return applied.convertToFormat(Format_U8_Grayscale);
}

static void precisionAndEdges()
{
	Canvas c;
	assert(c.setSize({257, 257}));
	c.toggle_quick_mask();
	const QRect pixel(0, 0, 1, 1);
	auto *layer = c.current_layer();
	assert(layer->format_ == Format_F16_Grayscale && layer->primary_panels.empty());
	assert(stroke(c, pixel, 1, 0x1p-20f).data()[0] == 0);
	assert(layer->rect() == pixel);
	assert(stroke(c, pixel, 0, 1).data()[0] == 0 && layer->primary_panels.empty());
	for (int i = 0; i < 10; ++i) stroke(c, pixel, 1, 0.001f);
	auto &tile = layer->primary_panels.at(0);
	const float strength = reinterpret_cast<const Float16Gray *>(tile.scanLine(0))->v;
	assert(std::abs(strength - 0.01f) < 0.0001f);
	assert(stroke(c, pixel, 0, 0).data()[0] == 3);
	assert(stroke(c, pixel, 0.5f, 1).data()[0] == 128);
	assert(stroke(c, pixel, 0, 0.5f, Mode::Eraser).data()[0] == 64);
	assert(stroke(c, {-1, -1, 2, 2}, 1, 1).data()[0] == 0 && layer->rect() == pixel);
	stroke(c, pixel, 1, 1, Mode::Eraser);
	const QRect corner(255, 255, 3, 3);
	stroke(c, corner, 1, 1);
	assert(layer->rect() == QRect(255, 255, 2, 2) && layer->primary_panels.size() == 4);
	stroke(c, corner, 0, 1, Mode::Eraser);
	assert(layer->primary_panels.empty());
}

static void selections()
{
	Canvas c;
	assert(c.setSize({512, 512}));
	assert(c.changeSelection(Operation::SetSelection, {255, 254, 1, 4}, Bounds::Rectangle{}));
	assert(c.changeSelection(Operation::SubSelection, {255, 254, 1, 3}, Bounds::Rectangle{}));
	assert(c.selection_layer()->rect() == QRect(255, 257, 1, 1));
	assert(c.changeSelection(Operation::AddSelection, {250, 250, 12, 12}, Bounds::Ellipse{}));
	assert(c.renderSelection({255, 255, 1, 1}, nullptr).scanLine(0)[0] == 255);
	assert(c.trim({5, 3, 400, 400}));
	c.toggle_quick_mask();
	assert(c.selection_layer()->primary_panels.empty());
	Image mask(1, 1, Format_U8_Grayscale);
	assert(mask);
	mask.data()[0] = 128;
	Canvas::Layer limit;
	limit.setImage({250, 252}, mask);
	assert(c.addSelection(limit, {}, nullptr));
	const QRect r(249, 252, 3, 1);
	auto result = stroke(c, r, 0, 1);
	assert(result.data()[0] == 255 && result.data()[1] == 127 && result.data()[2] == 255);
	assert(c.trim({1, 1, 300, 300}));
	assert(c.selection_layer()->rect() == QRect(249, 251, 1, 1));
	c.toggle_quick_mask();
	assert(c.renderSelection({249, 251, 1, 1}, nullptr).scanLine(0)[0] == 127);
	c.toggle_quick_mask();
	c.clear();
	assert(!c.is_quick_mask() && c.selection_layer()->primary_panels.empty());
	assert(c.selection_layer()->format_ == Format_F16_Grayscale);
}

static void rollback()
{
	Canvas c;
	assert(c.setSize({512, 1}));
	c.toggle_quick_mask();
	auto *layer = c.current_layer();
	const QRect r(255, 0, 2, 1);
	stroke(c, r, 1, 1);
	const auto black = brush(r, 0, 1);
	std::atomic_bool canceled{true};
	assert(!c.paintToCurrentAlternate(black, {}, &canceled));
	assert(layer->alternate_panels.empty());
	assert(c.paintToCurrentAlternate(black, {}, nullptr));
	// A bad second tile must not commit the first tile's deletion.
	layer->alternate_panels.at(1).reset();
	assert(!layer->finishAlternatePanels(true, nullptr, {}));
	assert(layer->finishAlternatePanels(false, nullptr, {}));
	assert(layer->rect() == r && layer->alternate_panels.empty());
	assert(c.paintToCurrentAlternate(black, {}, nullptr));
	assert(layer->finishAlternatePanels(false, nullptr, {}));
	assert(layer->rect() == r);
}

int main()
{
	formats();
	precisionAndEdges();
	selections();
	rollback();
}
