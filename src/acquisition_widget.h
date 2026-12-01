#ifndef GNSS_SDR_MONITOR_ACQUISITION_WIDGET_H_
#define GNSS_SDR_MONITOR_ACQUISITION_WIDGET_H_

#include <boost/circular_buffer.hpp>
#include <QChartView>
#include <QLineSeries>
#include <QScatterSeries>
#include <QWidget>

class QLabel; 
class QSpinBox; 

class AcquisitionWidget : public QWidget
{
    Q_OBJECT

    public: 
        explicit AcquisitionWidget(QWidget *parent = nullptr); 

    public slots: 
        void addData(int channel, int prn, qreal time_s, qreal delay_samples, qreal doppler_hz); 
        void redraw(); 
        void clear(); 

    private: 
        QtCharts::QChartView *createChart(const QString &title, const QString &ylabel, QtCharts::QXYSeries *series); 
        void updateSeries(QtCharts::QChartView *view, QtCharts::QXYSeries *series, const boost::circular_buffer<QPointF> &buffer); 

        QSpinBox *m_channelSpinBox = nullptr; 
        QLabel *m_prnLabel = nullptr; 

        QtCharts::QChartView *m_delayChartView = nullptr; 
        QtCharts::QScatterSeries *m_delaySeries = nullptr; 
        QtCharts::QChartView *m_dopplerChartView = nullptr; 
        QtCharts::QLineSeries *m_dopplerSeries = nullptr; 

        boost::circular_buffer<QPointF> m_delayBuffer; 
        boost::circular_buffer<QPointF> m_dopplerBuffer; 
        int m_prn = 0; 
}; 


#endif // GNSS_SDR_MONITOR_ACQUISITION_WIDGET_H_