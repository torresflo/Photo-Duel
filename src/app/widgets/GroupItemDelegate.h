#pragma once

#include <QStyledItemDelegate>

class GroupItemDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;

private:
    static constexpr QSize coverSize{96, 72};
    static constexpr int cardHeight = 88;
    static constexpr int dateHeaderHeight = 30;
    static constexpr int cardMargin = 4;
    static constexpr int padding = 8;
    static constexpr int stackOffset = 3;
    static constexpr int decisionBarHeight = 4;
    static constexpr double cardRadius = 6.0;
    static constexpr double coverRadius = 4.0;
    static constexpr double doneCoverOpacity = 0.45;

    static bool hasDateHeader(const QModelIndex& index);
    static QDate startDate(const QModelIndex& index);
    static QColor backgroundColor(const QStyleOptionViewItem& option);
    static QColor textColor(const QStyleOptionViewItem& option);
    static QColor mutedTextColor(const QStyleOptionViewItem& option);
    static QRectF centeredCrop(const QSizeF& source, const QSizeF& target);

    void paintDateHeader(QPainter* painter, const QRect& rect, const QStyleOptionViewItem& option,
                         const QModelIndex& index) const;
    void paintCard(QPainter* painter, const QRect& rect, const QStyleOptionViewItem& option) const;
    void paintCover(QPainter* painter, const QRect& area, const QStyleOptionViewItem& option, const QModelIndex& index) const;
    void paintStackLayer(QPainter* painter, const QRect& rect, const QStyleOptionViewItem& option) const;
    void paintCountBadge(QPainter* painter, const QRect& cover, qsizetype photoCount) const;
    void paintDoneBadge(QPainter* painter, const QRect& cover, bool isFullyRejected) const;
    void paintTexts(QPainter* painter, const QRect& area, const QStyleOptionViewItem& option, const QModelIndex& index) const;
    void paintDecisionBar(QPainter* painter, const QRect& rect, const QStyleOptionViewItem& option,
                          const QModelIndex& index) const;
};
