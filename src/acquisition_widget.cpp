#include "acquisition_widget.h"
#include <QChart>
#include <QGraphicsLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QSpinBox>
#include <QVBoxLayout>
#include <limits>

AcquisitionWidget::AcquisitionWidget(QWidget *parent) : QWidget(parent)
{
    m_delayBuffer.set_capacity(600);
    m_dopplerBuffer.set_capacity(600);

    // Channel selector row.
    auto *selectorLayout = new QHBoxLayout();
    selectorLayout->addWidget(new QLabel("Channel:", this));
    m_channelSpinBox = new QSpinBox(this);
    m_channelSpinBox->setRange(0, 999);
    m_channelSpinBox->setValue(7);
    selectorLayout->addWidget(m_channelSpinBox);
    m_prnLabel = new QLabel("PRN: -", this);
    selectorLayout->addWidget(m_prnLabel);
    selectorLayout->addStretch();

    // Charts.
    m_delaySeries = new QtCharts::QScatterSeries();
    m_delaySeries->setMarkerSize(5.0);
    m_delayChartView = createChart("Code Delay vs Time", "Delay [samples]", m_delaySeries);

    m_dopplerSeries = new QtCharts::QLineSeries();
    m_dopplerChartView = createChart("Doppler vs Time", "Doppler [Hz]", m_dopplerSeries);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(selectorLayout);
    layout->addWidget(m_delayChartView);
    layout->addWidget(m_dopplerChartView);

    // Changing channel starts a fresh plot.
    connect(m_channelSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, &AcquisitionWidget::clear);
}

QtCharts::QChartView *AcquisitionWidget::createChart(const QString &title, const QString &yLabel, QtCharts::QXYSeries *series)
{
    auto *view = new QtCharts::QChartView(this);
    QtCharts::QChart *chart = view->chart();
    chart->addSeries(series);
    chart->setTitle(title);
    chart->legend()->hide();
    chart->createDefaultAxes();
    chart->axes(Qt::Horizontal).back()->setTitleText("Time [s]");
    chart->axes(Qt::Vertical).back()->setTitleText(yLabel);
    chart->layout()->setContentsMargins(0, 0, 0, 0);
    view->setRenderHint(QPainter::Antialiasing);
    return view;
}

void AcquisitionWidget::addData(int channel, int prn, qreal time_s, qreal delay_samples, qreal doppler_hz)
{
    if (channel != m_channelSpinBox->value())
    {
        return;
    }
    if (prn != m_prn)
    {
        clear();
        m_prn = prn;
        m_prnLabel->setText(QString("PRN: %1").arg(prn));
    }
    m_delayBuffer.push_back(QPointF(time_s, delay_samples));
    m_dopplerBuffer.push_back(QPointF(time_s, doppler_hz));
}

void AcquisitionWidget::redraw()
{
    updateSeries(m_delayChartView, m_delaySeries, m_delayBuffer);
    updateSeries(m_dopplerChartView, m_dopplerSeries, m_dopplerBuffer);
}

void AcquisitionWidget::updateSeries(QtCharts::QChartView *view, QtCharts::QXYSeries *series, const boost::circular_buffer<QPointF> &buffer)
{
    if (buffer.empty())
    {
        return;
    }

    double min_x = std::numeric_limits<double>::max();
    double max_x = -std::numeric_limits<double>::max();
    double min_y = std::numeric_limits<double>::max();
    double max_y = -std::numeric_limits<double>::max();

    QVector<QPointF> points;
    points.reserve(static_cast<int>(buffer.size()));
    for (const QPointF &p : buffer)
    {
        points << p;
        min_x = std::min(min_x, p.x());
        max_x = std::max(max_x, p.x());
        min_y = std::min(min_y, p.y());
        max_y = std::max(max_y, p.y());
    }
    series->replace(points);

    // Avoid a zero-height axis when every value is identical.
    if (max_y - min_y < 1.0)
    {
        min_y -= 1.0;
        max_y += 1.0;
    }
    view->chart()->axes(Qt::Horizontal).back()->setRange(min_x, max_x);
    view->chart()->axes(Qt::Vertical).back()->setRange(min_y, max_y);
}

void AcquisitionWidget::clear()
{
    m_delayBuffer.clear();
    m_dopplerBuffer.clear();
    m_delaySeries->clear();
    m_dopplerSeries->clear();
    m_prn = 0;
    m_prnLabel->setText("PRN: -");
}
