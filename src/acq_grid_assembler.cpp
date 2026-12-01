#include "acq_grid_assembler.h"
#include <algorithm>

AcqGridAssembler::AcqGridAssembler(QObject *parent) : QObject(parent) {}

void AcqGridAssembler::startFrame(Partial &p, const gnss_sdr::AcqGridRow &row)
{
    if (p.count > 0 && !p.emitted)
    {
        m_droppedFrames++;  // the previous search never completed
    }

    AcqGridFrame &f = p.frame;
    f.channel_id = row.channel_id();
    f.prn = row.prn();
    f.search_id = row.search_id();
    f.time_s = row.fs() > 0 ? static_cast<double>(row.samplestamp_samples()) / static_cast<double>(row.fs()) : 0.0;
    f.num_rows = row.num_rows();
    f.num_delays = row.num_delays();
    f.delay_decimation = std::max(1U, row.delay_decimation());
    f.doppler_min_hz = row.doppler_min_hz();
    f.doppler_step_hz = row.doppler_step_hz();
    f.peak_delay_index = row.peak_delay_index();
    f.peak_doppler_hz = row.peak_doppler_hz();
    f.test_statistic = row.test_statistic();
    f.threshold = row.threshold();
    f.positive = row.positive();
    f.magnitude.assign(static_cast<size_t>(f.num_rows) * f.num_delays, 0.0F);

    p.received.assign(f.num_rows, false);
    p.count = 0;
    p.emitted = false;
}

void AcqGridAssembler::addRow(const gnss_sdr::AcqGridRow &row)
{
    Partial &p = m_partials[row.channel_id()];

    if (p.received.empty() || row.search_id() != p.frame.search_id)
    {
        startFrame(p, row);
    }
    if (p.emitted)
    {
        return;  // a late duplicate of a frame we already delivered
    }

    const unsigned r = row.row_index();
    if (r >= p.frame.num_rows || row.magnitude_size() != static_cast<int>(p.frame.num_delays) || p.received[r])
    {
        return;  // malformed or duplicate row
    }

    std::copy(row.magnitude().begin(), row.magnitude().end(),
        p.frame.magnitude.begin() + static_cast<std::ptrdiff_t>(r) * p.frame.num_delays);
    p.received[r] = true;

    if (++p.count == p.frame.num_rows)
    {
        p.emitted = true;
        emit frameReady(p.frame);
    }
}
