#pragma once

#include <QAbstractButton>
#include <QHash>
#include <QIcon>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPropertyAnimation>
#include <QSvgRenderer>
#include <QWidget>

inline QPixmap svgPixmap(const QString &name, const QString &color = "#a1a1aa", int size = 16, qreal dpr = 2.0) {
    static const QHash<QString, QString> svgs = {
        {"panel-left", R"(<rect x="3" y="3" width="18" height="18" rx="2"/><path d="M9 3v18"/>)"},
        {"panel-right", R"(<rect x="3" y="3" width="18" height="18" rx="2"/><path d="M15 3v18"/>)"},
        {"columns", R"(<rect x="3" y="3" width="18" height="18" rx="2"/><path d="M12 3v18"/>)"},
        {"arrow-left", R"(<path d="M19 12H5"/><path d="m12 19-7-7 7-7"/>)"},
        {"arrow-right", R"(<path d="M5 12h14"/><path d="m12 5 7 7-7 7"/>)"},
        {"search", R"(<circle cx="11" cy="11" r="8"/><path d="m21 21-4.3-4.3"/>)"},
        {"plus", R"(<path d="M5 12h14"/><path d="M12 5v14"/>)"},
        {"clock", R"(<circle cx="12" cy="12" r="10"/><polyline points="12 6 12 12 16 14"/>)"},
        {"briefcase", R"(<rect width="20" height="14" x="2" y="7" rx="2" ry="2"/><path d="M16 21V5a2 2 0 0 0-2-2h-4a2 2 0 0 0-2 2v16"/>)"},
        {"folder", R"(<path d="M20 20a2 2 0 0 0 2-2V8a2 2 0 0 0-2-2h-7.9a2 2 0 0 1-1.69-.9L9.6 3.9A2 2 0 0 0 7.93 3H4a2 2 0 0 0-2 2v13a2 2 0 0 0 2 2Z"/>)"},
        {"folder-open", R"(<path d="m6 14 1.5-2.9A2 2 0 0 1 9.24 10H20a2 2 0 0 1 1.94 2.5l-1.54 6a2 2 0 0 1-1.95 1.5H4a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h3.9a2 2 0 0 1 1.69.9l.81 1.2a2 2 0 0 0 1.67.9H18a2 2 0 0 1 2 2v2"/>)"},
        {"folder-plus", R"(<path d="M12 10v6"/><path d="M9 13h6"/><path d="M20 20a2 2 0 0 0 2-2V8a2 2 0 0 0-2-2h-7.9a2 2 0 0 1-1.69-.9L9.6 3.9A2 2 0 0 0 7.93 3H4a2 2 0 0 0-2 2v13a2 2 0 0 0 2 2Z"/>)"},
        {"filter", R"(<line x1="3" x2="21" y1="6" y2="6"/><line x1="7" x2="17" y1="12" y2="12"/><line x1="10" x2="14" y1="18" y2="18"/>)"},
        {"settings", R"(<path d="M12.22 2h-.44a2 2 0 0 0-2 2v.18a2 2 0 0 1-1 1.73l-.43.25a2 2 0 0 1-2 0l-.15-.08a2 2 0 0 0-2.73.73l-.22.38a2 2 0 0 0 .73 2.73l.15.1a2 2 0 0 1 1 1.72v.51a2 2 0 0 1-1 1.74l-.15.09a2 2 0 0 0-.73 2.73l.22.38a2 2 0 0 0 2.73.73l.15-.08a2 2 0 0 1 2 0l.43.25a2 2 0 0 1 1 1.73V20a2 2 0 0 0 2 2h.44a2 2 0 0 0 2-2v-.18a2 2 0 0 1 1-1.73l.43-.25a2 2 0 0 1 2 0l.15.08a2 2 0 0 0 2.73-.73l.22-.39a2 2 0 0 0-.73-2.73l-.15-.08a2 2 0 0 1-1-1.74v-.5a2 2 0 0 1 1-1.74l.15-.09a2 2 0 0 0 .73-2.73l-.22-.38a2 2 0 0 0-2.73-.73l-.15.08a2 2 0 0 1-2 0l-.43-.25a2 2 0 0 1-1-1.73V4a2 2 0 0 0-2-2z"/><circle cx="12" cy="12" r="3"/>)"},
        {"bell", R"(<path d="M6 8a6 6 0 0 1 12 0c0 7 3 9 3 9H3s3-2 3-9"/><path d="M10.3 21a1.94 1.94 0 0 0 3.4 0"/>)"},
        {"more-vertical", R"(<circle cx="12" cy="12" r="1"/><circle cx="12" cy="5" r="1"/><circle cx="12" cy="19" r="1"/>)"},
        {"monitor", R"(<rect width="20" height="14" x="2" y="3" rx="2"/><line x1="8" x2="16" y1="21" y2="21"/><line x1="12" x2="12" y1="17" y2="21"/>)"},
        {"shield", R"(<path d="M20 13c0 5-3.5 7.5-7.66 8.95a1 1 0 0 1-.67-.01C7.5 20.5 4 18 4 13V6a1 1 0 0 1 1-1c2 0 4.5-1.2 6.24-2.72a1.17 1.17 0 0 1 1.52 0C14.51 3.81 17 5 19 5a1 1 0 0 1 1 1z"/><path d="M12 8v4"/><path d="M12 16h.01"/>)"},
        {"mic", R"(<path d="M12 2a3 3 0 0 0-3 3v7a3 3 0 0 0 6 0V5a3 3 0 0 0-3-3Z"/><path d="M19 10v2a7 7 0 0 1-14 0v-2"/><line x1="12" x2="12" y1="19" y2="22"/>)"},
        {"chevron-down", R"(<path d="m6 9 6 6 6-6"/>)"},
        {"chevron-right", R"(<path d="m9 18 6-6-6-6"/>)"},
        {"x", R"(<path d="M18 6 6 18"/><path d="m6 6 12 12"/>)"},
        {"minus", R"(<path d="M5 12h14"/>)"},
        {"square", R"(<rect width="14" height="14" x="5" y="5" rx="2"/>)"},
        {"circle-stop", R"(<rect width="10" height="10" x="7" y="7" rx="1.5" fill="currentColor" stroke="none"/>)"},
        {"terminal", R"(<polyline points="4 17 10 11 4 5"/><line x1="12" x2="20" y1="19" y2="19"/>)"},
        {"file-code", R"(<path d="M15 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V7Z"/><path d="M14 2v4a2 2 0 0 0 2 2h4"/><path d="m10 13-2 2 2 2"/><path d="m14 17 2-2-2-2"/>)"},
        {"paperclip", R"(<path d="m21.44 11.05-9.19 9.19a6 6 0 0 1-8.49-8.49l8.57-8.57A4 4 0 1 1 18 8.84l-8.59 8.57a2 2 0 0 1-2.83-2.83l8.49-8.48"/>)"},
        {"at-sign", R"(<circle cx="12" cy="12" r="4"/><path d="M16 8v5a3 3 0 0 0 6 0v-1a10 10 0 1 0-4 8"/>)"},
        {"globe", R"(<circle cx="12" cy="12" r="10"/><path d="M12 2a14.5 14.5 0 0 0 0 20 14.5 14.5 0 0 0 0-20"/><path d="M2 12h20"/>)"},
        {"gauge", R"(<path d="m12 14 4-4"/><path d="M3.34 19a10 10 0 1 1 17.32 0"/>)"},
        {"refresh", R"(<path d="M3 12a9 9 0 0 1 9-9 9.75 9.75 0 0 1 6.74 2.74L21 8"/><path d="M21 3v5h-5"/><path d="M21 12a9 9 0 0 1-9 9 9.75 9.75 0 0 1-6.74-2.74L3 16"/><path d="M8 16H3v5"/>)"},
        {"trash", R"(<path d="M3 6h18"/><path d="M19 6v14c0 1-1 2-2 2H7c-1 0-2-1-2-2V6"/><path d="M8 6V4c0-1 1-2 2-2h4c1 0 2 1 2 2v2"/>)"},
        {"copy", R"(<rect width="14" height="14" x="8" y="8" rx="2" ry="2"/><path d="M4 16c-1.1 0-2-.9-2-2V4c0-1.1.9-2 2-2h10c1.1 0 2 .9 2 2"/>)"},
        {"thumbs-up", R"(<path d="M7 10v12"/><path d="M15 5.88 14 10h5.83a2 2 0 0 1 1.92 2.56l-2.33 8A2 2 0 0 1 17.5 22H4a2 2 0 0 1-2-2v-8a2 2 0 0 1 2-2h2.76a2 2 0 0 0 1.79-1.11L12 2a3.13 3.13 0 0 1 3 3.88Z"/>)"},
        {"thumbs-down", R"(<path d="M17 14V2"/><path d="M9 18.12 10 14H4.17a2 2 0 0 1-1.92-2.56l2.33-8A2 2 0 0 1 6.5 2H20a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2h-2.76a2 2 0 0 0-1.79 1.11L12 22a3.13 3.13 0 0 1-3-3.88Z"/>)"},
        {"check", R"(<path d="M20 6 9 17l-5-5"/>)"},
        {"wrench", R"(<path d="M14.7 6.3a1 1 0 0 0 0 1.4l1.6 1.6a1 1 0 0 0 1.4 0l3.77-3.77a6 6 0 0 1-7.94 7.94l-6.91 6.91a2.12 2.12 0 0 1-3-3l6.91-6.91a6 6 0 0 1 7.94-7.94l-3.76 3.76z"/>)"},
    };

    const QString body = svgs.value(name, R"(<circle cx="12" cy="12" r="8"/>)");
    const QString svg = QString(
        R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="%1" stroke-width="1.65" stroke-linecap="round" stroke-linejoin="round">%2</svg>)"
    ).arg(color, body);

    QSvgRenderer renderer(svg.toUtf8());
    const int px = qRound(size * dpr);
    QPixmap pm(px, px);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    renderer.render(&p);
    pm.setDevicePixelRatio(dpr);
    return pm;
}

inline QIcon svgIcon(const QString &name, const QString &color = "#a1a1aa", int size = 15) {
    QIcon icon;
    icon.addPixmap(svgPixmap(name, color, size), QIcon::Normal);
    icon.addPixmap(svgPixmap(name, "#f4f4f5", size), QIcon::Active);
    return icon;
}

class AntigravityLogoWidget : public QWidget {
public:
    explicit AntigravityLogoWidget(int size = 58, QWidget *parent = nullptr)
        : QWidget(parent), m_size(size) {
        setFixedSize(size, size);
        setAttribute(Qt::WA_TranslucentBackground);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal s = m_size / 64.0;
        p.scale(s, s);

        QPainterPath path;
        path.moveTo(32.0, 10.0);
        path.cubicTo(25.5, 10.0, 21.8, 16.4, 17.8, 29.2);
        path.cubicTo(14.5, 39.8, 11.2, 46.8, 8.2, 50.6);
        path.cubicTo(7.1, 52.0, 8.1, 53.6, 9.8, 53.3);
        path.cubicTo(15.4, 52.3, 20.6, 47.2, 24.4, 39.6);
        path.cubicTo(26.7, 35.0, 29.1, 32.8, 32.0, 32.8);
        path.cubicTo(34.9, 32.8, 37.3, 35.0, 39.6, 39.6);
        path.cubicTo(43.4, 47.2, 48.6, 52.3, 54.2, 53.3);
        path.cubicTo(55.9, 53.6, 56.9, 52.0, 55.8, 50.6);
        path.cubicTo(52.8, 46.8, 49.5, 39.8, 46.2, 29.2);
        path.cubicTo(42.2, 16.4, 38.5, 10.0, 32.0, 10.0);
        path.closeSubpath();

        QLinearGradient grad(0, 8, 0, 56);
        grad.setColorAt(0.0, QColor("#3f3f46"));
        grad.setColorAt(0.55, QColor("#27272a"));
        grad.setColorAt(1.0, QColor("#18181b"));
        p.fillPath(path, grad);
    }

private:
    int m_size;
};

class CircularProgressRing : public QWidget {
public:
    explicit CircularProgressRing(int percent = 59, int size = 24, QWidget *parent = nullptr)
        : QWidget(parent), m_percent(percent), m_size(size) {
        setFixedSize(size, size);
        setAttribute(Qt::WA_TranslucentBackground);
    }
    void setPercent(int pct) { m_percent = qBound(0, pct, 100); update(); }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r(2.5, 2.5, m_size - 5.0, m_size - 5.0);
        p.setPen(QPen(QColor(255, 255, 255, 28), 2.5, Qt::SolidLine, Qt::RoundCap));
        p.drawEllipse(r);
        const QColor arcColor = m_percent >= 50 ? QColor("#4ade80") : m_percent >= 20 ? QColor("#fbbf24") : QColor("#ef4444");
        p.setPen(QPen(arcColor, 2.5, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(r, 90 * 16, -qRound(m_percent * 3.6 * 16));
    }

private:
    int m_percent;
    int m_size;
};

class ToggleSwitch : public QAbstractButton {
    Q_OBJECT
    Q_PROPERTY(qreal offset READ offset WRITE setOffset)
public:
    explicit ToggleSwitch(bool checked = false, QWidget *parent = nullptr) : QAbstractButton(parent) {
        setCheckable(true);
        setChecked(checked);
        setFixedSize(38, 22);
        setCursor(Qt::PointingHandCursor);
        m_offset = checked ? 1.0 : 0.0;
        connect(this, &QAbstractButton::toggled, this, [this](bool on) {
            auto *anim = new QPropertyAnimation(this, "offset", this);
            anim->setDuration(150);
            anim->setEasingCurve(QEasingCurve::OutCubic);
            anim->setStartValue(m_offset);
            anim->setEndValue(on ? 1.0 : 0.0);
            anim->start(QAbstractAnimation::DeleteWhenStopped);
        });
    }
    qreal offset() const { return m_offset; }
    void setOffset(qreal v) { m_offset = v; update(); }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QColor bg = isChecked() ? QColor("#3b82f6") : QColor(255, 255, 255, 34);
        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawRoundedRect(rect(), 11, 11);
        const qreal x = 3.0 + m_offset * (width() - 22.0);
        p.setBrush(QColor("#ffffff"));
        p.drawEllipse(QRectF(x, 3.0, 16.0, 16.0));
    }

private:
    qreal m_offset = 0.0;
};
