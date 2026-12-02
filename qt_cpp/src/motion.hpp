#pragma once

#include "icons.hpp"
#include <QApplication>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScreen>
#include <QTimer>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <functional>

inline void smoothFadeIn(QWidget *w, int duration = 160, qreal start = 0.0) {
    auto *eff = qobject_cast<QGraphicsOpacityEffect *>(w->graphicsEffect());
    if (!eff) {
        eff = new QGraphicsOpacityEffect(w);
        w->setGraphicsEffect(eff);
    }
    eff->setOpacity(start);
    auto *anim = new QPropertyAnimation(eff, "opacity", w);
    anim->setDuration(duration);
    anim->setStartValue(start);
    anim->setEndValue(1.0);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

inline void animateDrawerWidth(QWidget *w, bool show, int targetWidth, int duration = 200) {
    w->setVisible(true);
    const int startW = show ? 0 : w->width();
    const int endW = show ? targetWidth : 0;
    auto *anim = new QPropertyAnimation(w, "maximumWidth", w);
    anim->setDuration(duration);
    anim->setStartValue(startW);
    anim->setEndValue(endW);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    if (!show) {
        QObject::connect(anim, &QPropertyAnimation::finished, w, [w]() { w->setVisible(false); });
    } else {
        QObject::connect(anim, &QPropertyAnimation::finished, w, [w, targetWidth]() { w->setFixedWidth(targetWidth); });
    }
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

struct GlassButtonStyle {
    qreal idleAlpha = 0.0;
    qreal hoverAlpha = 0.09;
    qreal borderAlpha = 0.0;
    int radius = 9;
    QString padding = "5px 10px";
    QString textColor = "#d4d4d8";
    QString hoverTextColor = "#ffffff";
    int fontSize = 12;
    int fontWeight = 500;
    bool alignLeft = false;
};

class GlassButton : public QPushButton {
public:
    using Style = GlassButtonStyle;

    explicit GlassButton(const QString &text = {}, const Style &st = Style{}, QWidget *parent = nullptr)
        : QPushButton(text, parent), m_st(st), m_alpha(st.idleAlpha) {
        setCursor(Qt::PointingHandCursor);
        m_anim = new QVariantAnimation(this);
        m_anim->setDuration(160);
        m_anim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_alpha = v.toReal();
            applyTextStyle(m_alpha > (m_st.idleAlpha + m_st.hoverAlpha) * 0.5);
            update();
        });
        m_shimmer = new QVariantAnimation(this);
        m_shimmer->setDuration(420);
        m_shimmer->setEasingCurve(QEasingCurve::OutCubic);
        m_shimmer->setStartValue(-0.3);
        m_shimmer->setEndValue(1.3);
        connect(m_shimmer, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_shimmerPos = v.toReal();
            update();
        });
        applyTextStyle(false);
    }

protected:
    void enterEvent(QEnterEvent *e) override {
        QPushButton::enterEvent(e);
        m_hovered = true;
        m_anim->stop();
        m_anim->setStartValue(m_alpha);
        m_anim->setEndValue(m_st.hoverAlpha);
        m_anim->start();
        m_shimmer->stop();
        m_shimmer->start();
    }
    void leaveEvent(QEvent *e) override {
        QPushButton::leaveEvent(e);
        m_hovered = false;
        m_anim->stop();
        m_anim->setStartValue(m_alpha);
        m_anim->setEndValue(m_st.idleAlpha);
        m_anim->start();
    }
    void paintEvent(QPaintEvent *e) override {
        if (rect().isEmpty()) return;
        {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setRenderHint(QPainter::SmoothPixmapTransform, true);

            const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
            const qreal rad = qMin<qreal>(m_st.radius, r.height() * 0.5);

            if (m_alpha > 0.002 || m_st.borderAlpha > 0.002) {
                QPainterPath path;
                path.addRoundedRect(r, rad, rad);

                QLinearGradient bgGrad(r.topLeft(), r.bottomLeft());
                const int topA = qBound(0, qRound((m_alpha * 1.25) * 255), 255);
                const int botA = qBound(0, qRound((m_alpha * 0.78) * 255), 255);
                bgGrad.setColorAt(0.0, QColor(255, 255, 255, topA));
                bgGrad.setColorAt(1.0, QColor(255, 255, 255, botA));
                p.fillPath(path, bgGrad);

                if (m_shimmer->state() == QAbstractAnimation::Running) {
                    const qreal cx = m_shimmerPos * r.width();
                    QLinearGradient shGrad(cx - 36, 0, cx + 36, 0);
                    shGrad.setColorAt(0.0, QColor(255, 255, 255, 0));
                    shGrad.setColorAt(0.5, QColor(255, 255, 255, 26));
                    shGrad.setColorAt(1.0, QColor(255, 255, 255, 0));
                    p.fillPath(path, shGrad);
                }

                const qreal ba = qMin(0.22, m_st.borderAlpha + (m_hovered ? 0.045 : 0.0));
                if (ba > 0.002) {
                    QLinearGradient brdGrad(r.topLeft(), r.bottomLeft());
                    brdGrad.setColorAt(0.0, QColor(255, 255, 255, qRound(ba * 1.35 * 255)));
                    brdGrad.setColorAt(1.0, QColor(255, 255, 255, qRound(ba * 0.65 * 255)));
                    p.setPen(QPen(QBrush(brdGrad), 1.0));
                    p.drawPath(path);
                }
            }
        }
        QPushButton::paintEvent(e);
    }

private:
    void applyTextStyle(bool hovered) {
        const QString align = m_st.alignLeft ? "text-align: left;" : "";
        const QString tc = hovered ? m_st.hoverTextColor : m_st.textColor;
        setStyleSheet(QString(
            "QPushButton { background: transparent; color: %1; border: none; border-radius: %2px; padding: %3; "
            "font-size: %4px; font-weight: %5; %6 }"
        ).arg(tc).arg(m_st.radius).arg(m_st.padding).arg(m_st.fontSize).arg(m_st.fontWeight).arg(align));
    }

    Style m_st;
    qreal m_alpha;
    qreal m_shimmerPos = -0.3;
    bool m_hovered = false;
    QVariantAnimation *m_anim;
    QVariantAnimation *m_shimmer;
};

struct PopoverItem {
    QString label;
    std::function<void()> onClick;
    bool checked = false;
    QString badge;
    QString icon;
    QString groupHeader;
    bool separator = false;
};

class _PopoverRow : public QFrame {
public:
    _PopoverRow(const PopoverItem &it, std::function<void()> closeFn, QWidget *parent = nullptr)
        : QFrame(parent), m_cb(it.onClick), m_close(std::move(closeFn)) {
        setCursor(Qt::PointingHandCursor);
        setObjectName("PopoverRow");
        const QString bgIdle = it.checked ? "rgba(59, 130, 246, 0.16)" : "transparent";
        const QString bgHover = it.checked ? "rgba(59, 130, 246, 0.24)" : "rgba(255, 255, 255, 0.08)";
        setStyleSheet(QString(
            "#PopoverRow { background-color: %1; border: none; border-radius: 9px; }"
            "#PopoverRow:hover { background-color: %2; }"
        ).arg(bgIdle, bgHover));

        auto *hl = new QHBoxLayout(this);
        hl->setContentsMargins(10, 6, 10, 6);
        hl->setSpacing(8);

        if (!it.icon.isEmpty()) {
            auto *ic = new QLabel;
            ic->setPixmap(svgPixmap(it.icon, "#a1a1aa", 14));
            ic->setStyleSheet("background: transparent; border: none;");
            hl->addWidget(ic);
        }

        auto *lbl = new QLabel(it.label);
        lbl->setStyleSheet(QString("color: %1; font-size: 12.5px; font-weight: %2; background: transparent; border: none;")
                               .arg(it.checked ? "#ffffff" : "#e4e4e7")
                               .arg(it.checked ? 500 : 400));
        hl->addWidget(lbl, 1);

        if (!it.badge.isEmpty()) {
            auto *bd = new QLabel(it.badge);
            bd->setStyleSheet(
                "color: #a1a1aa; background: rgba(255,255,255,0.08); border-radius: 6px; padding: 1px 7px; font-size: 10.5px; border: none;"
            );
            hl->addWidget(bd);
        }

        if (it.checked) {
            auto *chk = new QLabel;
            chk->setPixmap(svgPixmap("check", "#3b82f6", 14));
            chk->setStyleSheet("background: transparent; border: none;");
            hl->addWidget(chk);
        }
    }

protected:
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton) {
            auto cb = m_cb;
            auto closeFn = m_close;
            closeFn();
            if (cb) QTimer::singleShot(0, cb);
        }
    }

private:
    std::function<void()> m_cb;
    std::function<void()> m_close;
};

class GlassPopover : public QFrame {
public:
    GlassPopover(const QVector<PopoverItem> &items, const QString &title = {}, int minWidth = 236, QWidget *parent = nullptr)
        : QFrame(parent) {
        setWindowFlags(Qt::Popup | Qt::FramelessWindowHint);
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_DeleteOnClose);

        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(10, 10, 10, 10);

        auto *card = new QFrame;
        card->setMinimumWidth(minWidth);
        card->setObjectName("GlassPopoverCard");
        card->setStyleSheet(
            "#GlassPopoverCard {"
            "  background-color: rgba(24, 24, 29, 0.96);"
            "  border: 1px solid rgba(255, 255, 255, 0.12);"
            "  border-radius: 14px;"
            "}"
        );
        auto *shadow = new QGraphicsDropShadowEffect(card);
        shadow->setBlurRadius(26);
        shadow->setOffset(0, 8);
        shadow->setColor(QColor(0, 0, 0, 165));
        card->setGraphicsEffect(shadow);

        auto *vl = new QVBoxLayout(card);
        vl->setContentsMargins(6, 6, 6, 6);
        vl->setSpacing(2);

        if (!title.isEmpty()) {
            auto *tl = new QLabel(title);
            tl->setStyleSheet("color: #71717a; font-size: 10.5px; font-weight: 600; padding: 4px 10px; background: transparent; border: none;");
            vl->addWidget(tl);
        }

        for (const auto &it : items) {
            if (it.separator) {
                auto *sep = new QFrame;
                sep->setFixedHeight(1);
                sep->setStyleSheet("background-color: rgba(255,255,255,0.07); margin: 3px 6px; border: none;");
                vl->addWidget(sep);
                continue;
            }
            if (!it.groupHeader.isEmpty()) {
                auto *gh = new QLabel(it.groupHeader);
                gh->setStyleSheet("color: #71717a; font-size: 10px; font-weight: 600; letter-spacing: 0.6px; padding: 6px 10px 2px 10px; background: transparent; border: none;");
                vl->addWidget(gh);
                continue;
            }
            vl->addWidget(new _PopoverRow(it, [this]() { close(); }));
        }

        outer->addWidget(card);
        adjustSize();
    }

    void popupAt(QWidget *anchor, bool preferAbove = true) {
        adjustSize();
        const QSize sz = sizeHint();
        QScreen *scr = QApplication::screenAt(anchor->mapToGlobal(QPoint(0, 0)));
        if (!scr) scr = QApplication::primaryScreen();

        QPoint pos = preferAbove
            ? anchor->mapToGlobal(QPoint(-8, -sz.height() + 4))
            : anchor->mapToGlobal(QPoint(-8, anchor->height() - 2));

        if (scr) {
            const QRect avail = scr->availableGeometry();
            if (pos.y() < avail.top()) pos = anchor->mapToGlobal(QPoint(-8, anchor->height() - 2));
            if (pos.y() + sz.height() > avail.bottom()) pos.setY(qMax(avail.top(), avail.bottom() - sz.height()));
            if (pos.x() + sz.width() > avail.right()) pos.setX(qMax(avail.left(), avail.right() - sz.width()));
            if (pos.x() < avail.left()) pos.setX(avail.left());
        }

        move(pos);
        setWindowOpacity(0.0);
        show();
        auto *anim = new QPropertyAnimation(this, "windowOpacity", this);
        anim->setDuration(120);
        anim->setStartValue(0.0);
        anim->setEndValue(1.0);
        anim->setEasingCurve(QEasingCurve::OutCubic);
        anim->start(QAbstractAnimation::DeleteWhenStopped);
    }
};

class GlassToast : public QFrame {
public:
    explicit GlassToast(QWidget *parent) : QFrame(parent) {
        setObjectName("GlassToast");
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setVisible(false);
        setStyleSheet(
            "#GlassToast {"
            "  background-color: rgba(28, 28, 34, 0.94);"
            "  border: 1px solid rgba(255, 255, 255, 0.14);"
            "  border-radius: 12px;"
            "}"
        );
        auto *sh = new QGraphicsDropShadowEffect(this);
        sh->setBlurRadius(20);
        sh->setOffset(0, 6);
        sh->setColor(QColor(0, 0, 0, 150));
        setGraphicsEffect(sh);

        auto *hl = new QHBoxLayout(this);
        hl->setContentsMargins(14, 9, 14, 9);
        hl->setSpacing(8);
        m_dot = new QFrame;
        m_dot->setFixedSize(7, 7);
        hl->addWidget(m_dot);
        m_lbl = new QLabel;
        m_lbl->setStyleSheet("color: #f4f4f5; font-size: 12px; font-weight: 500; background: transparent; border: none;");
        hl->addWidget(m_lbl);

        m_hideTimer = new QTimer(this);
        m_hideTimer->setSingleShot(true);
        connect(m_hideTimer, &QTimer::timeout, this, [this]() { setVisible(false); });
    }

    void showMessage(const QString &msg, bool error = false) {
        m_dot->setStyleSheet(QString("background-color: %1; border-radius: 3px; border: none;").arg(error ? "#ef4444" : "#3b82f6"));
        m_lbl->setText(msg);
        adjustSize();
        if (parentWidget()) {
            const int x = parentWidget()->width() - width() - 20;
            const int y = parentWidget()->height() - height() - 20;
            move(qMax(12, x), qMax(12, y));
        }
        raise();
        setVisible(true);
        smoothFadeIn(this, 140);
        m_hideTimer->start(3200);
    }

private:
    QFrame *m_dot;
    QLabel *m_lbl;
    QTimer *m_hideTimer;
};
