#include "MyToolButton.h"

#include <QPainter>
#include <QStyle>
#include <QStyleOptionToolButton>



MyToolButton::MyToolButton(QWidget *parent)
	: QToolButton(parent)
{
	connect(this, &QToolButton::clicked, [this]() {
		emit clicked(this);
	});
}

void MyToolButton::paintEvent(QPaintEvent *event)
{
	QPainter painter(this);
	{
		QStyleOptionToolButton opt;
		opt.rect = rect();
		opt.state = QStyle::State_Enabled | QStyle::State_Raised;
		opt.subControls = QStyle::SC_ToolButton;
		if (isChecked()) {
			opt.state |= QStyle::State_On;
		}
		style()->drawComplexControl(QStyle::CC_ToolButton, &opt, &painter, this);
	}
	{
		painter.save();
		// painter.setCompositionMode(QPainter::CompositionMode_Difference);
		{
			QRect rect = this->rect();
			rect.adjust(4, 4, -4, -4);
			icon().paint(&painter, rect, Qt::AlignCenter, isEnabled() ? QIcon::Normal : QIcon::Disabled, isChecked() ? QIcon::On : QIcon::Off);
		}
		painter.restore();
	}

	// QToolButton::paintEvent(event);
}
