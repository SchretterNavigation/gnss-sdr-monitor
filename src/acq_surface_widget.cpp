#include "acq_surface_widget.h"
#include <QLabel>
#include <QLinearGradient>
#include <QVBoxLayout>
#include <QtDataVisualization/Q3DCamera>
#include <QtDataVisualization/Q3DTheme>
#include <QtDataVisualization/QValue3DAxis>
#include <algorithm>
#include <cmath>

using namespace QtDataVisualization;

AcqSurfaceWidget::AcqSurfaceWidget(QWidget *parent) : QWidget(parent)
{
    // Q3DSurface is a QWindow (OpenGL), so it needs a container to live in a widget layout
    m_graph = new Q3DSurface();
    QWidget *container = QWidget::createWindowContainer(m_graph, this);  // container now owns m_graph
    container->setMinimumSize(400, 300);
    container->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    m_title = new QLabel("Waiting for acquisition grid...", this);
    m_title->setAlignment(Qt::AlignCenter);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_title);
    layout->addWidget(container, 1);

    // Series + proxy (series owns the proxy, graph owns the series)
    m_proxy = new QSurfaceDataProxy();
    m_series = new QSurface3DSeries(m_proxy);
    m_series->setDrawMode(QSurface3DSeries::DrawSurface);
    m_series->setFlatShadingEnabled(false);

    QLinearGradient gradient;  // viridis-like, low -> high
    gradient.setColorAt(0.00, QColor(68, 1, 84));
    gradient.setColorAt(0.25, QColor(59, 82, 139));
    gradient.setColorAt(0.50, QColor(33, 145, 140));
    gradient.setColorAt(0.75, QColor(94, 201, 98));
    gradient.setColorAt(1.00, QColor(253, 231, 37));
    m_series->setBaseGradient(gradient);
    m_series->setColorStyle(Q3DTheme::ColorStyleRangeGradient);
    m_graph->addSeries(m_series);

    // Axes: X = code delay, Z = Doppler, Y (vertical) = normalized magnitude
    m_graph->axisX()->setTitle("Code delay [samples]");
    m_graph->axisZ()->setTitle("Doppler [Hz]");
    m_graph->axisY()->setTitle("Normalized |R|²");
    m_graph->axisX()->setTitleVisible(true);
    m_graph->axisY()->setTitleVisible(true);
    m_graph->axisZ()->setTitleVisible(true);
    m_graph->axisY()->setRange(0.0F, 1.0F);

    // Square floor: the X:Z length ratio is fixed at 1:1 regardless of axis units.
    // The default (0.0) scales by axis range, and 2000 samples vs ~20000 Hz gives a ~1:10 strip.
    m_graph->setHorizontalAspectRatio(1.0);

    m_graph->scene()->activeCamera()->setCameraPreset(Q3DCamera::CameraPresetIsometricRight);
    m_graph->setShadowQuality(QAbstract3DGraph::ShadowQualityNone);  // faster redraws
    m_graph->setSelectionMode(QAbstract3DGraph::SelectionItem);
}

void AcqSurfaceWidget::setFrame(const AcqGridFrame &f)
{
    if (f.num_rows == 0 || f.num_delays == 0 || f.magnitude.empty())
    {
        return;
    }
    const float max_val = *std::max_element(f.magnitude.begin(), f.magnitude.end());
    if (max_val <= 0.0F)
    {
        return;
    }

    // One QSurfaceDataRow per Doppler bin. X and Z must increase along columns and rows.
    auto *data = new QSurfaceDataArray;
    data->reserve(static_cast<int>(f.num_rows));
    for (unsigned row = 0; row < f.num_rows; row++)
    {
        const auto doppler = static_cast<float>(f.doppler_min_hz + row * f.doppler_step_hz);
        auto *dataRow = new QSurfaceDataRow(static_cast<int>(f.num_delays));
        for (unsigned d = 0; d < f.num_delays; d++)
        {
            const auto delay = static_cast<float>(d * f.delay_decimation);
            (*dataRow)[static_cast<int>(d)].setPosition(QVector3D(delay, f.at(row, d) / max_val, doppler));
        }
        *data << dataRow;
    }
    m_proxy->resetArray(data);  // proxy takes ownership and frees the previous array

    m_graph->axisX()->setRange(0.0F, static_cast<float>(f.num_delays * f.delay_decimation));
    m_graph->axisZ()->setRange(static_cast<float>(f.doppler_min_hz),
        static_cast<float>(f.doppler_min_hz + (f.num_rows - 1) * f.doppler_step_hz));

    // Highlight gnss-sdr's peak; a selected point gets a value label
    const int peak_row = static_cast<int>(std::lround((f.peak_doppler_hz - f.doppler_min_hz) / f.doppler_step_hz));
    const int peak_col = static_cast<int>(f.peak_delay_index / f.delay_decimation);
    m_series->setSelectedPoint(QPoint(peak_row, peak_col));

    m_title->setText(QString("Ch %1  PRN %2  t=%3 s  |  peak: delay %4, Doppler %5 Hz  |  stat %6 / thr %7  %8")
                         .arg(f.channel_id)
                         .arg(f.prn)
                         .arg(f.time_s, 0, 'f', 2)
                         .arg(f.peak_delay_index)
                         .arg(f.peak_doppler_hz, 0, 'f', 0)
                         .arg(f.test_statistic, 0, 'f', 1)
                         .arg(f.threshold, 0, 'f', 1)
                         .arg(f.positive ? "DETECTED" : "no detection"));
}

void AcqSurfaceWidget::clear()
{
    m_proxy->resetArray(nullptr);  // deletes the old array, leaves an empty one
    m_title->setText("Waiting for acquisition grid...");
}
