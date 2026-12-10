#include "widgets/GroupItemDelegate.h"

#include "models/GroupListModel.h"
#include "theme/Theme.h"

#include <QLocale>
#include <QPainter>
#include <QPainterPath>

void GroupItemDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);

    QRect itemRect = option.rect;
    if (hasDateHeader(index)) {
        paintDateHeader(painter, itemRect.adjusted(0, 0, 0, dateHeaderHeight - itemRect.height()), option, index);
        itemRect.setTop(itemRect.top() + dateHeaderHeight);
    }
    const QRect card = itemRect.adjusted(cardMargin, cardMargin / 2, -cardMargin, -cardMargin / 2);
    paintCard(painter, card, option);

    const QRect coverArea(QPoint(card.left() + padding, card.center().y() - coverSize.height() / 2), coverSize);
    paintCover(painter, coverArea, option, index);

    const int textLeft = coverArea.right() + 1 + 2 * padding;
    const QRect textArea(textLeft, card.top() + padding, card.right() - padding - textLeft, card.height() - 2 * padding);
    paintTexts(painter, textArea, option, index);
    painter->restore();
}

QSize GroupItemDelegate::sizeHint(const QStyleOptionViewItem&, const QModelIndex& index) const
{
    return QSize(coverSize.width(), cardHeight + (hasDateHeader(index) ? dateHeaderHeight : 0));
}

bool GroupItemDelegate::hasDateHeader(const QModelIndex& index)
{
    return index.row() == 0 || startDate(index.siblingAtRow(index.row() - 1)) != startDate(index);
}

QDate GroupItemDelegate::startDate(const QModelIndex& index)
{
    return index.data(GroupListModel::StartTimeRole).toDateTime().date();
}

QColor GroupItemDelegate::backgroundColor(const QStyleOptionViewItem& option)
{
    if (option.state & QStyle::State_Selected)
        return option.palette.color(QPalette::Highlight);
    if (option.state & QStyle::State_MouseOver)
        return option.palette.color(QPalette::AlternateBase);
    return option.palette.color(QPalette::Window);
}

QColor GroupItemDelegate::textColor(const QStyleOptionViewItem& option)
{
    return option.palette.color(option.state & QStyle::State_Selected ? QPalette::HighlightedText : QPalette::Text);
}

QColor GroupItemDelegate::mutedTextColor(const QStyleOptionViewItem& option)
{
    if (!(option.state & QStyle::State_Selected))
        return option.palette.color(QPalette::PlaceholderText);
    QColor color = option.palette.color(QPalette::HighlightedText);
    color.setAlpha(190);
    return color;
}

QRectF GroupItemDelegate::centeredCrop(const QSizeF& source, const QSizeF& target)
{
    const double scale = std::max(target.width() / source.width(), target.height() / source.height());
    const QSizeF cropped(target.width() / scale, target.height() / scale);
    return QRectF(QPointF((source.width() - cropped.width()) / 2, (source.height() - cropped.height()) / 2), cropped);
}

void GroupItemDelegate::paintDateHeader(QPainter* painter, const QRect& rect, const QStyleOptionViewItem& option,
                                        const QModelIndex& index) const
{
    QFont font = option.font;
    font.setBold(true);
    painter->setFont(font);
    painter->setPen(option.palette.color(QPalette::PlaceholderText));
    const QString text = QLocale::c().toString(startDate(index), "dddd d MMMM yyyy");
    painter->drawText(rect.adjusted(cardMargin + padding, 0, -padding, -6), Qt::AlignLeft | Qt::AlignBottom, text);
}

void GroupItemDelegate::paintCard(QPainter* painter, const QRect& rect, const QStyleOptionViewItem& option) const
{
    if (!(option.state & (QStyle::State_Selected | QStyle::State_MouseOver)))
        return;
    QPainterPath path;
    path.addRoundedRect(rect, cardRadius, cardRadius);
    painter->fillPath(path, backgroundColor(option));
}

void GroupItemDelegate::paintCover(QPainter* painter, const QRect& area, const QStyleOptionViewItem& option,
                                   const QModelIndex& index) const
{
    const qsizetype photoCount = index.data(GroupListModel::PhotoCountRole).toLongLong();
    const bool isDone = index.data(GroupListModel::IsDoneRole).toBool();
    const QRect cover = area.adjusted(0, 2 * stackOffset, -2 * stackOffset, 0);
    if (photoCount > 2)
        paintStackLayer(painter, cover.translated(2 * stackOffset, -2 * stackOffset), option);
    paintStackLayer(painter, cover.translated(stackOffset, -stackOffset), option);

    QPainterPath path;
    path.addRoundedRect(cover, coverRadius, coverRadius);
    painter->setOpacity(isDone ? doneCoverOpacity : 1.0);
    const QImage thumbnail = index.data(GroupListModel::CoverRole).value<QImage>();
    if (thumbnail.isNull()) {
        painter->fillPath(path, option.palette.color(QPalette::Mid));
    } else {
        painter->save();
        painter->setClipPath(path);
        painter->drawImage(QRectF(cover), thumbnail, centeredCrop(thumbnail.size(), cover.size()));
        painter->restore();
    }
    painter->setOpacity(1.0);

    paintCountBadge(painter, cover, photoCount);
    if (isDone)
        paintDoneBadge(painter, cover, index.data(GroupListModel::KeptCountRole).toLongLong() == 0);
}

void GroupItemDelegate::paintStackLayer(QPainter* painter, const QRect& rect, const QStyleOptionViewItem& option) const
{
    QPainterPath path;
    path.addRoundedRect(rect, coverRadius, coverRadius);
    QColor fill = option.palette.color(QPalette::Mid);
    if (option.state & QStyle::State_Selected)
        fill = option.palette.color(QPalette::HighlightedText);
    fill.setAlpha(option.state & QStyle::State_Selected ? 120 : 255);
    painter->setPen(QPen(backgroundColor(option), 1.5));
    painter->setBrush(fill);
    painter->drawPath(path);
}

void GroupItemDelegate::paintCountBadge(QPainter* painter, const QRect& cover, qsizetype photoCount) const
{
    QFont font = painter->font();
    font.setBold(true);
    const QFontMetrics metrics(font);
    const QString text = QString::number(photoCount);
    const QSize size(metrics.horizontalAdvance(text) + 10, metrics.height() + 2);
    const QRect badge(cover.right() - 3 - size.width(), cover.bottom() - 3 - size.height(), size.width(), size.height());
    QPainterPath path;
    path.addRoundedRect(badge, size.height() / 2.0, size.height() / 2.0);
    painter->fillPath(path, QColor(0, 0, 0, 170));
    painter->setFont(font);
    painter->setPen(Qt::white);
    painter->drawText(badge, Qt::AlignCenter, text);
}

void GroupItemDelegate::paintDoneBadge(QPainter* painter, const QRect& cover, bool isFullyRejected) const
{
    const int diameter = 20;
    const QRect badge(cover.left() + 4, cover.top() + 4, diameter, diameter);
    painter->setPen(Qt::NoPen);
    painter->setBrush(isFullyRejected ? Theme::rejectColor() : Theme::keepColor());
    painter->drawEllipse(badge);
    painter->setPen(Qt::white);
    painter->drawText(badge, Qt::AlignCenter, isFullyRejected ? "✖" : "✔");
}

void GroupItemDelegate::paintTexts(QPainter* painter, const QRect& area, const QStyleOptionViewItem& option,
                                   const QModelIndex& index) const
{
    QFont timeFont = option.font;
    timeFont.setBold(true);
    timeFont.setPointSizeF(timeFont.pointSizeF() + 1);
    const QFontMetrics timeMetrics(timeFont);
    const QRect timeRect(area.left(), area.top(), area.width(), timeMetrics.height());
    painter->setFont(timeFont);
    painter->setPen(textColor(option));
    painter->drawText(timeRect, Qt::AlignLeft | Qt::AlignVCenter,
                      index.data(GroupListModel::StartTimeRole).toDateTime().toString("HH:mm:ss"));

    painter->setFont(option.font);
    painter->setPen(mutedTextColor(option));
    painter->drawText(timeRect, Qt::AlignRight | Qt::AlignVCenter,
                      QString("#%1").arg(index.data(GroupListModel::GroupNumberRole).toInt()));
    const QRect detailRect(area.left(), timeRect.bottom() + 3, area.width(), option.fontMetrics.height());
    const QString details = tr("%1 photos · %2 s")
                                .arg(index.data(GroupListModel::PhotoCountRole).toLongLong())
                                .arg(index.data(GroupListModel::SpanSecondsRole).toDouble(), 0, 'f', 1);
    painter->drawText(detailRect, Qt::AlignLeft | Qt::AlignVCenter,
                      option.fontMetrics.elidedText(details, Qt::ElideRight, detailRect.width()));

    const QRect bar(area.left(), area.bottom() - decisionBarHeight + 1, area.width(), decisionBarHeight);
    paintDecisionBar(painter, bar, option, index);
}

void GroupItemDelegate::paintDecisionBar(QPainter* painter, const QRect& rect, const QStyleOptionViewItem& option,
                                         const QModelIndex& index) const
{
    const qsizetype photoCount = std::max<qsizetype>(index.data(GroupListModel::PhotoCountRole).toLongLong(), 1);
    const qsizetype kept = index.data(GroupListModel::KeptCountRole).toLongLong();
    const qsizetype rejected = index.data(GroupListModel::RejectedCountRole).toLongLong();
    const int keptWidth = static_cast<int>(rect.width() * kept / photoCount);
    const int rejectedWidth = static_cast<int>(rect.width() * rejected / photoCount);

    QColor track = option.palette.color(option.state & QStyle::State_Selected ? QPalette::HighlightedText : QPalette::Mid);
    if (option.state & QStyle::State_Selected)
        track.setAlpha(80);
    QPainterPath path;
    path.addRoundedRect(rect, decisionBarHeight / 2.0, decisionBarHeight / 2.0);
    painter->save();
    painter->setClipPath(path);
    painter->fillRect(rect, track);
    painter->fillRect(QRect(rect.left(), rect.top(), keptWidth, rect.height()), Theme::keepColor());
    painter->fillRect(QRect(rect.left() + keptWidth, rect.top(), rejectedWidth, rect.height()), Theme::rejectColor());
    painter->restore();
}
