#ifndef GNSS_SDR_MONITOR_ACQ_HEATMAP_WIDGET_H_
#define GNSS_SDR_MONITOR_ACQ_HEATMAP_WIDGET_H_

#include "acq_grid_assembler.h"
#include <QImage>
#include <QWidget>

class AcqHeatmapWidget : public QWidget
{
    Q_OBJECT

public:
    explicit AcqHeatmapWidget(QWidget *parent = nullptr);
    QSize sizeHint() const override { return QSize(700, 400); }

public slots:
    void setFrame(const AcqGridFrame &frame);
    void clear();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    static QRgb colormap(float t);  // t in [0, 1] -> colour

    QImage m_image;        // num_delays x num_rows, one pixel per grid cell
    AcqGridFrame m_frame;  // metadata of the frame on screen (magnitude cleared after imaging)
    bool m_hasFrame = false;
    static constexpr float kDynamicRangeDb = 25.0F;  // colour spans [max - 25 dB, max]
};

#endif  // GNSS_SDR_MONITOR_ACQ_HEATMAP_WIDGET_H_
