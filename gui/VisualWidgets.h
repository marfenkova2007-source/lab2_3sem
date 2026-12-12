#pragma once
// Виджеты визуализации. Рисуются вручную через QPainter, дополнительных библиотек (QtCharts) не нужно.
#include <QColor>
#include <QFont>
#include <QFontMetrics>
#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QWidget>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace Palette {
inline QColor Bst() { return QColor("#E4572E"); }
inline QColor Avl() { return QColor("#2E86AB"); }
inline QColor HashChain() { return QColor("#3BB273"); }
inline QColor HashOpen() { return QColor("#9B5DE5"); }
inline QColor Text() { return QColor("#1F2937"); }
inline QColor Muted() { return QColor("#6B7280"); }
inline QColor Grid() { return QColor("#E5E7EB"); }
}  // namespace Palette

// ---------------------------------------------------------------- дерево

struct VisualNode {
    QString label;
    int depth = 0;
    int x = 0;          // порядковый номер при симметричном обходе — горизонтальная позиция
    int parent = -1;    // индекс родителя в векторе, -1 у корня
};

// Раскладывает дерево для рисования. Узлы глубже maxDepth не берутся (большие деревья не нужно рисовать целиком).
template <class Node>
int LayoutTree(const Node* node, int depth, int maxDepth, int parent,
               std::vector<VisualNode>& out, int& counter) {
    if(node==nullptr || depth>maxDepth) { return -1; }
    int index = static_cast<int>(out.size());
    out.push_back(VisualNode());
    LayoutTree(node->left, depth+1, maxDepth, index, out, counter);
    out[index].x = counter++;
    out[index].depth = depth;
    out[index].parent = parent;
    QString label = QString::fromStdString(node->item.key);
    if(label.size()>12) { label = label.left(11) + QString::fromUtf8("…"); }
    out[index].label = label;
    LayoutTree(node->right, depth+1, maxDepth, index, out, counter);
    return index;
}

class TreeView : public QWidget {
private:
    std::vector<VisualNode> nodes;
    QColor accent;
    QString message;
    static constexpr int RowHeight = 62;

    void UpdateSize() {
        int maxDepth = 0, maxX = 0;
        for(const VisualNode& n : nodes) { maxDepth = std::max(maxDepth, n.depth); maxX = std::max(maxX, n.x); }
        int spacing = Spacing();
        setMinimumSize((maxX+1)*spacing + 40, (maxDepth+1)*RowHeight + 40);
        update();
    }
    int Spacing() const {
        QFontMetrics fm(font());
        int widest = 0;
        for(const VisualNode& n : nodes) { widest = std::max(widest, fm.horizontalAdvance(n.label)); }
        return std::max(46, widest + 22);
    }

public:
    explicit TreeView(QWidget* parent = nullptr) : QWidget(parent), accent(Palette::Avl()) {}

    void SetNodes(const std::vector<VisualNode>& newNodes, const QColor& color, const QString& text = QString()) {
        nodes = newNodes;
        accent = color;
        message = text;
        UpdateSize();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), QColor("#FFFFFF"));

        if(nodes.empty()) {
            p.setPen(Palette::Muted());
            p.drawText(rect(), Qt::AlignCenter, message.isEmpty() ? QString::fromUtf8("Дерево пусто") : message);
            return;
        }
        int spacing = Spacing();
        auto center = [&](const VisualNode& n) { return QPointF(20 + spacing*(n.x+0.5), 30 + RowHeight*n.depth); };

        p.setPen(QPen(QColor("#9CA3AF"), 1.5));
        for(const VisualNode& n : nodes) {
            if(n.parent>=0) { p.drawLine(center(nodes[n.parent]), center(n)); }
        }
        QFontMetrics fm(font());
        for(const VisualNode& n : nodes) {
            QPointF c = center(n);
            double w = std::max(30, fm.horizontalAdvance(n.label) + 14);
            QRectF box(c.x()-w/2, c.y()-13, w, 26);
            QColor fill = accent.lighter(100 + std::min(n.depth, 6)*12);
            p.setPen(QPen(accent.darker(125), 1.2));
            p.setBrush(fill);
            p.drawRoundedRect(box, 9, 9);
            p.setPen(QColor("#FFFFFF"));
            p.drawText(box, Qt::AlignCenter, n.label);
        }
        if(!message.isEmpty()) {
            p.setPen(Palette::Muted());
            p.drawText(QRectF(10, height()-24, width()-20, 20), Qt::AlignLeft | Qt::AlignVCenter, message);
        }
    }
};

// ---------------------------------------------------------------- хеш-таблица

class HashView : public QWidget {
private:
    std::vector<size_t> profile;
    bool openAddressing = false;
    static constexpr int Cell = 15;
    static constexpr int Gap = 3;
    static constexpr size_t MaxCells = 6000;

    int Columns() const { return std::max(1, (width()-24) / (Cell+Gap)); }
    void UpdateHeight() {
        size_t shown = std::min(profile.size(), MaxCells);
        int rows = static_cast<int>((shown + Columns() - 1) / Columns());
        setMinimumHeight(rows*(Cell+Gap) + 80);
    }
    QColor CellColor(size_t value) const {
        if(openAddressing) {
            if(value==1) { return Palette::HashOpen(); }
            if(value==2) { return QColor("#F59E0B"); }   // «удалено»
            return Palette::Grid();
        }
        if(value==0) { return Palette::Grid(); }
        if(value==1) { return QColor("#86EFAC"); }
        if(value==2) { return QColor("#FACC15"); }
        if(value==3) { return QColor("#FB923C"); }
        return QColor("#EF4444");
    }

public:
    explicit HashView(QWidget* parent = nullptr) : QWidget(parent) {}

    void SetProfile(const std::vector<size_t>& newProfile, bool open) {
        profile = newProfile;
        openAddressing = open;
        UpdateHeight();
        update();
    }

protected:
    void resizeEvent(QResizeEvent*) override { UpdateHeight(); }

    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#FFFFFF"));
        if(profile.empty()) {
            p.setPen(Palette::Muted());
            p.drawText(rect(), Qt::AlignCenter, QString::fromUtf8("Таблица пуста"));
            return;
        }
        // легенда
        struct Item { QColor color; QString text; };
        std::vector<Item> legend;
        if(openAddressing) {
            legend = { {Palette::Grid(), QString::fromUtf8("свободно")}, {Palette::HashOpen(), QString::fromUtf8("занято")},
                       {QColor("#F59E0B"), QString::fromUtf8("удалено")} };
        }
        else {
            legend = { {Palette::Grid(), QString::fromUtf8("пусто")}, {QColor("#86EFAC"), "1"}, {QColor("#FACC15"), "2"},
                       {QColor("#FB923C"), "3"}, {QColor("#EF4444"), QString::fromUtf8("4 и больше")} };
        }
        int x = 12;
        p.setPen(Palette::Muted());
        p.drawText(QPointF(x, 18), openAddressing ? QString::fromUtf8("Ячейки:") : QString::fromUtf8("Длина цепочки в корзине:"));
        x += QFontMetrics(font()).horizontalAdvance(openAddressing ? QString::fromUtf8("Ячейки:") : QString::fromUtf8("Длина цепочки в корзине:")) + 14;
        for(const Item& item : legend) {
            p.setBrush(item.color);
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(QRectF(x, 7, 14, 14), 3, 3);
            p.setPen(Palette::Text());
            p.drawText(QPointF(x+19, 18), item.text);
            x += 19 + QFontMetrics(font()).horizontalAdvance(item.text) + 16;
        }

        int columns = Columns();
        size_t shown = std::min(profile.size(), MaxCells);
        p.setPen(Qt::NoPen);
        for(size_t i=0; i<shown; ++i) {
            int col = static_cast<int>(i % columns), row = static_cast<int>(i / columns);
            p.setBrush(CellColor(profile[i]));
            p.drawRoundedRect(QRectF(12 + col*(Cell+Gap), 40 + row*(Cell+Gap), Cell, Cell), 3, 3);
        }
        if(profile.size()>shown) {
            p.setPen(Palette::Muted());
            p.drawText(QPointF(12, height()-12),
                       QString::fromUtf8("Показаны первые %1 из %2 ячеек").arg(shown).arg(profile.size()));
        }
    }
};

// ---------------------------------------------------------------- график

struct ChartSeries {
    QString name;
    QColor color;
    std::vector<QPointF> points;
};

class ChartWidget : public QWidget {
private:
    std::vector<ChartSeries> series;
    QString title, xLabel, yLabel;
    bool logY = false;

    static double NiceStep(double range, int ticks) {
        double raw = range / std::max(1, ticks);
        double magnitude = std::pow(10.0, std::floor(std::log10(raw)));
        double norm = raw / magnitude;
        double nice = norm<1.5 ? 1 : norm<3 ? 2 : norm<7 ? 5 : 10;
        return nice * magnitude;
    }
    static QString FormatNumber(double v) {
        if(std::fabs(v)>=1e6) { return QString::number(v/1e6, 'g', 3) + "M"; }
        if(std::fabs(v)>=1e4) { return QString::number(v/1e3, 'g', 3) + "k"; }
        return QString::number(v, 'g', 4);
    }

public:
    explicit ChartWidget(QWidget* parent = nullptr) : QWidget(parent) { setMinimumSize(420, 300); }

    void SetData(const QString& t, const QString& x, const QString& y, const std::vector<ChartSeries>& s, bool log) {
        title = t; xLabel = x; yLabel = y; series = s; logY = log;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), QColor("#FFFFFF"));

        QFont bold = font();
        bold.setBold(true);
        p.setFont(bold);
        p.setPen(Palette::Text());
        p.drawText(QRectF(0, 6, width(), 22), Qt::AlignCenter, title);
        p.setFont(font());

        double xMax = 0, yMin = 1e300, yMax = 0;
        bool any = false;
        for(const ChartSeries& s : series) {
            for(const QPointF& pt : s.points) {
                any = true;
                xMax = std::max(xMax, pt.x());
                yMax = std::max(yMax, pt.y());
                if(pt.y()>0) { yMin = std::min(yMin, pt.y()); }
            }
        }
        if(!any) {
            p.setPen(Palette::Muted());
            p.drawText(rect(), Qt::AlignCenter, QString::fromUtf8("Нет данных. Запустите замеры."));
            return;
        }
        if(yMax<=0) { yMax = 1; }
        if(yMin>yMax) { yMin = yMax; }

        const int left = 72, right = 170, top = 38, bottom = 52;
        QRectF plot(left, top, std::max(50, width()-left-right), std::max(50, height()-top-bottom));

        // шкалы
        double yLo = 0, yHi = yMax;
        double logLo = 0, logHi = 1;
        if(logY) {
            logLo = std::floor(std::log10(std::max(yMin, 1e-6)));
            logHi = std::ceil(std::log10(yMax));
            if(logHi<=logLo) { logHi = logLo + 1; }
        }
        else {
            double step = NiceStep(yMax, 5);
            yHi = std::ceil(yMax/step) * step;
        }
        double xStep = NiceStep(xMax, 6);
        double xHi = std::ceil(xMax/xStep) * xStep;

        auto mapX = [&](double x) { return plot.left() + plot.width() * (x / xHi); };
        auto mapY = [&](double y) {
            double t;
            if(logY) { t = (std::log10(std::max(y, std::pow(10.0, logLo))) - logLo) / (logHi - logLo); }
            else { t = (y - yLo) / (yHi - yLo); }
            return plot.bottom() - plot.height() * t;
        };

        // сетка и подписи осей
        p.setPen(QPen(Palette::Grid(), 1));
        if(logY) {
            for(int e=static_cast<int>(logLo); e<=static_cast<int>(logHi); ++e) {
                double y = mapY(std::pow(10.0, e));
                p.setPen(QPen(Palette::Grid(), 1));
                p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
                p.setPen(Palette::Muted());
                p.drawText(QRectF(0, y-9, left-8, 18), Qt::AlignRight | Qt::AlignVCenter, FormatNumber(std::pow(10.0, e)));
            }
        }
        else {
            double step = NiceStep(yMax, 5);
            for(double v=0; v<=yHi+step*0.01; v+=step) {
                double y = mapY(v);
                p.setPen(QPen(Palette::Grid(), 1));
                p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
                p.setPen(Palette::Muted());
                p.drawText(QRectF(0, y-9, left-8, 18), Qt::AlignRight | Qt::AlignVCenter, FormatNumber(v));
            }
        }
        for(double v=0; v<=xHi+xStep*0.01; v+=xStep) {
            double x = mapX(v);
            p.setPen(QPen(Palette::Grid(), 1));
            p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
            p.setPen(Palette::Muted());
            p.drawText(QRectF(x-30, plot.bottom()+4, 60, 18), Qt::AlignCenter, FormatNumber(v));
        }
        p.setPen(QPen(QColor("#9CA3AF"), 1.4));
        p.drawLine(plot.bottomLeft(), plot.bottomRight());
        p.drawLine(plot.bottomLeft(), plot.topLeft());

        p.setPen(Palette::Text());
        p.drawText(QRectF(plot.left(), height()-24, plot.width(), 18), Qt::AlignCenter, xLabel);
        p.save();
        p.translate(14, plot.center().y());
        p.rotate(-90);
        p.drawText(QRectF(-plot.height()/2, -8, plot.height(), 18), Qt::AlignCenter,
                   logY ? yLabel + QString::fromUtf8(" (лог. шкала)") : yLabel);
        p.restore();

        // линии
        p.setClipRect(plot.adjusted(-4, -4, 4, 4));
        for(const ChartSeries& s : series) {
            if(s.points.empty()) { continue; }
            p.setPen(QPen(s.color, 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            std::vector<QPointF> pts;
            for(const QPointF& pt : s.points) { pts.push_back(QPointF(mapX(pt.x()), mapY(pt.y()))); }
            for(size_t i=1; i<pts.size(); ++i) { p.drawLine(pts[i-1], pts[i]); }
            p.setBrush(s.color);
            for(const QPointF& pt : pts) { p.drawEllipse(pt, 3.8, 3.8); }
        }
        p.setClipping(false);

        // легенда
        double ly = plot.top() + 4;
        for(const ChartSeries& s : series) {
            p.setPen(QPen(s.color, 3));
            p.drawLine(QPointF(plot.right()+16, ly+8), QPointF(plot.right()+36, ly+8));
            p.setPen(Palette::Text());
            p.drawText(QRectF(plot.right()+42, ly, right-46, 18), Qt::AlignLeft | Qt::AlignVCenter, s.name);
            ly += 22;
        }
    }
};
