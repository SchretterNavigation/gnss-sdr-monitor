#ifndef GNSS_SDR_MONITOR_ACQ_GRID_ASSEMBLER_H_
#define GNSS_SDR_MONITOR_ACQ_GRID_ASSEMBLER_H_

#include "acq_grid.pb.h"
#include <QHash>
#include <QObject>
#include <cstdint>
#include <vector>

// One complete acquisition search grid, rebuilt from its AcqGridRow datagrams
struct AcqGridFrame
{
    int channel_id = 0;
    unsigned prn = 0;
    uint64_t search_id = 0;
    double time_s = 0.0;             // signal time of the search
    unsigned num_rows = 0;           // Doppler bins
    unsigned num_delays = 0;         // values per row, as sent (after decimation)
    unsigned delay_decimation = 1;
    double doppler_min_hz = 0.0;
    double doppler_step_hz = 0.0;
    unsigned peak_delay_index = 0;   // full-resolution delay units
    double peak_doppler_hz = 0.0;
    float test_statistic = 0.0F;
    float threshold = 0.0F;
    bool positive = false;
    std::vector<float> magnitude;    // row-major: magnitude[row * num_delays + delay]

    float at(unsigned row, unsigned delay) const { return magnitude[static_cast<size_t>(row) * num_delays + delay]; }
};

class AcqGridAssembler : public QObject
{
    Q_OBJECT

public:
    explicit AcqGridAssembler(QObject *parent = nullptr);
    void addRow(const gnss_sdr::AcqGridRow &row);
    uint64_t droppedFrames() const { return m_droppedFrames; }

signals:
    void frameReady(const AcqGridFrame &frame);

private:
    struct Partial
    {
        AcqGridFrame frame;
        std::vector<bool> received;  // which rows have arrived
        unsigned count = 0;
        bool emitted = false;
    };

    void startFrame(Partial &p, const gnss_sdr::AcqGridRow &row);

    QHash<int, Partial> m_partials;  // one in-progress frame per channel
    uint64_t m_droppedFrames = 0;
};

#endif  // GNSS_SDR_MONITOR_ACQ_GRID_ASSEMBLER_H_
