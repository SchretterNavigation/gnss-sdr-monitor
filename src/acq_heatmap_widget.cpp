#include "acq_heatmap_widget.h"
#include <QPainter>
#include <algorithm>
#include <cmath>

AcqHeatmapWidget::AcqHeatmapWidget(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(400, 250);
}

QRgb AcqHeatmapWidget::colormap(float t)
{
    // Viridis-like: dark purple -> blue -> teal -> green -> yellow
    static const QColor stops[] = {QColor(68, 1, 84), QColor(59, 82, 139), QColor(33, 145, 140),
        QColor(94, 201, 98), QColor(253, 231, 37)};
    constexpr int n = 5;
    t = std::max(0.0F, std::min(1.0F, t)) * (n - 1);
    const int i = std::min(static_cast<int>(t), n - 2);
    const float f = t - static_cast<float>(i);
    const QColor &a = stops[i];
    const QColor &b = stops[i + 1];
    return qRgb(static_cast<int>(a.red() + f * (b.red() - a.red())),
        static_cast<int>(a.green() + f * (b.green() - a.green())),
        static_cast<int>(a.blue() + f * (b.blue() - a.blue())));
}

void AcqHeatmapWidget::setFrame(const AcqGridFrame &frame)
{
    if (frame.num_rows == 0 || frame.num_delays == 0 || frame.magnitude.empty())
    {
        return;
    }
    const float max_val = *std::max_element(frame.magnitude.begin(), frame.magnitude.end());
    if (max_val <= 0.0F)
    {
        return;
    }

    m_image = QImage(static_cast<int>(frame.num_delays), static_cast<int>(frame.num_rows), QImage::Format_RGB32);
    for (unsigned row = 0; row < frame.num_rows; row++)
    {
        // QImage row 0 is the top, so the highest Doppler goes there
        auto *line = reinterpret_cast<QRgb *>(m_image.scanLine(static_cast<int>(frame.num_rows - 1 - row)));
        for (unsigned d = 0; d < frame.num_delays; d++)
        {
            const float v = std::max(frame.at(row, d), max_val * 1e-6F);  // avoid log10(0)
            const float db = 10.0F * std::log10(v / max_val);              // <= 0 dB
            line[d] = colormap(1.0F + db / kDynamicRangeDb);
        }
    }

    m_frame = frame;
    m_frame.magnitude.clear();  // only the metadata is needed for painting
    m_hasFrame = true;
    update();  // schedule a repaint
}

void AcqHeatmapWidget::clear()
{
    m_hasFrame = false;
    m_image = QImage();
    update();
}

void AcqHeatmapWidget::paintEvent(QPaintEvent * /*event*/)
{
    QPainter p(this);
    p.fillRect(rect(), palette().window());
    p.setPen(palette().text().color());

    if (!m_hasFrame)
    {
        p.drawText(rect(), Qt::AlignCenter, "Waiting for acquisition grid...");
        return;
    }

    const AcqGridFrame &f = m_frame;
    const QRect plot = rect().adjusted(75, 30, -15, -45);  // room for title and axis labels

    // Smooth scaling so a 1-cell-wide peak doesn't vanish when the plot is narrower than the image
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(plot, m_image);
    p.drawRect(plot);

    // Data -> pixel mapping
    const double delay_span = static_cast<double>(f.num_delays) * f.delay_decimation;  // full-res samples
    const double row_h = static_cast<double>(plot.height()) / f.num_rows;
    auto x_of = [&](double delay) { return plot.left() + delay / delay_span * plot.width(); };
    auto y_of = [&](double doppler) {
        const double row = (doppler - f.doppler_min_hz) / f.doppler_step_hz;  // fractional row index
        return plot.bottom() - (row + 0.5) * row_h;                           // centre of that row
    };

    const QFontMetrics fm(font());

    // X axis: code delay
    for (int i = 0; i <= 4; i++)
    {
        const double d = delay_span * i / 4.0;
        const int x = static_cast<int>(x_of(d));
        p.drawLine(x, plot.bottom(), x, plot.bottom() + 4);
        const QString s = QString::number(d, 'f', 0);
        p.drawText(x - fm.horizontalAdvance(s) / 2, plot.bottom() + 6 + fm.ascent(), s);
    }
    p.drawText(QRect(plot.left(), plot.bottom() + 22, plot.width(), 20), Qt::AlignCenter, "Code delay [samples]");

    // Y axis: Doppler
    const double dop_max = f.doppler_min_hz + (f.num_rows - 1) * f.doppler_step_hz;
    for (int i = 0; i <= 4; i++)
    {
        const double dop = f.doppler_min_hz + (dop_max - f.doppler_min_hz) * i / 4.0;
        const int y = static_cast<int>(y_of(dop));
        p.drawLine(plot.left() - 4, y, plot.left(), y);
        const QString s = QString::number(dop, 'f', 0);
        p.drawText(plot.left() - 7 - fm.horizontalAdvance(s), y + fm.ascent() / 2, s);
    }
    p.save();
    p.translate(12, plot.center().y());
    p.rotate(-90);
    p.drawText(QRect(-plot.height() / 2, -10, plot.height(), 20), Qt::AlignCenter, "Doppler [Hz]");
    p.restore();

    // Ring around the peak gnss-sdr reported, plus ticks on the plot edges.
    // A full crosshair would be drawn right over the 1-2 px wide peak and hide it.
    const int px = static_cast<int>(x_of(f.peak_delay_index + 0.5));
    const int py = static_cast<int>(y_of(f.peak_doppler_hz));
    constexpr int kRingRadius = 10;
    constexpr int kTickLength = 6;
    p.setPen(QPen(Qt::red, 2));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(QPoint(px, py), kRingRadius, kRingRadius);
    p.drawLine(px, plot.top() - kTickLength, px, plot.top());            // top edge
    p.drawLine(px, plot.bottom(), px, plot.bottom() + kTickLength);      // bottom edge
    p.drawLine(plot.left() - kTickLength, py, plot.left(), py);          // left edge
    p.drawLine(plot.right(), py, plot.right() + kTickLength, py);        // right edge


    // Title
    p.setPen(palette().text().color());
    const QString title = QString("Ch %1  PRN %2  t=%3 s  |  peak: delay %4, Doppler %5 Hz  |  stat %6 / thr %7  %8")
                              .arg(f.channel_id)
                              .arg(f.prn)
                              .arg(f.time_s, 0, 'f', 2)
                              .arg(f.peak_delay_index)
                              .arg(f.peak_doppler_hz, 0, 'f', 0)
                              .arg(f.test_statistic, 0, 'f', 1)
                              .arg(f.threshold, 0, 'f', 1)
                              .arg(f.positive ? "DETECTED" : "no detection");
    p.drawText(QRect(0, 6, width(), 20), Qt::AlignCenter, title);
}
