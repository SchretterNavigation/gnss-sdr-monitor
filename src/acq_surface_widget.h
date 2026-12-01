#ifndef GNSS_SDR_MONITOR_ACQ_SURFACE_WIDGET_H_
#define GNSS_SDR_MONITOR_ACQ_SURFACE_WIDGET_H_

#include "acq_grid_assembler.h"
#include <QWidget>
#include <QtDataVisualization/Q3DSurface>
#include <QtDataVisualization/QSurface3DSeries>
#include <QtDataVisualization/QSurfaceDataProxy>

class QLabel;

class AcqSurfaceWidget : public QWidget
{
    Q_OBJECT

public:
    explicit AcqSurfaceWidget(QWidget *parent = nullptr);
    QSize sizeHint() const override { return QSize(700, 500); }

public slots:
    void setFrame(const AcqGridFrame &frame);
    void clear();

private:
    QtDataVisualization::Q3DSurface *m_graph = nullptr;  // a QWindow, wrapped by a container widget
    QtDataVisualization::QSurfaceDataProxy *m_proxy = nullptr;
    QtDataVisualization::QSurface3DSeries *m_series = nullptr;
    QLabel *m_title = nullptr;
};

#endif  // GNSS_SDR_MONITOR_ACQ_SURFACE_WIDGET_H_
