#include "ubx_parser.h"

namespace
{
constexpr uint8_t kSync1 = 0xB5;
constexpr uint8_t kSync2 = 0x62;
constexpr size_t kHeaderLen = 6;      // sync(2) + class + id + length(2)
constexpr size_t kMaxPayload = 4096;  // larger than any message we expect; rejects false syncs

constexpr uint8_t kClassNav = 0x01;
constexpr uint8_t kIdNavPvt = 0x07;
constexpr size_t kNavPvtLen = 92;

// Little-endian field readers
uint32_t u4(const uint8_t *p)
{
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}
int32_t i4(const uint8_t *p) { return static_cast<int32_t>(u4(p)); }
}  // namespace

std::vector<UbxNavPvt> UbxParser::feed(const uint8_t *data, size_t len)
{
    std::vector<UbxNavPvt> out;
    m_buf.insert(m_buf.end(), data, data + len);

    size_t pos = 0;
    while (true)
    {
        // 1. Find the sync bytes
        while (pos + 1 < m_buf.size() && !(m_buf[pos] == kSync1 && m_buf[pos + 1] == kSync2))
            {
                pos++;
            }
        if (pos + kHeaderLen > m_buf.size())
            {
                break;  // header not complete yet
            }

        const uint8_t msg_class = m_buf[pos + 2];
        const uint8_t msg_id = m_buf[pos + 3];
        const size_t payload_len = static_cast<size_t>(m_buf[pos + 4]) |
                                   (static_cast<size_t>(m_buf[pos + 5]) << 8);
        if (payload_len > kMaxPayload)
            {
                pos++;  // false sync, search again from the next byte
                continue;
            }
        const size_t frame_len = kHeaderLen + payload_len + 2;
        if (pos + frame_len > m_buf.size())
            {
                break;  // wait for the rest of the frame
            }

        // 2. Fletcher-8 checksum over class, id, length and payload
        uint8_t ck_a = 0;
        uint8_t ck_b = 0;
        for (size_t i = pos + 2; i < pos + kHeaderLen + payload_len; i++)
            {
                ck_a += m_buf[i];
                ck_b += ck_a;
            }
        const size_t ck_pos = pos + kHeaderLen + payload_len;
        if (ck_a != m_buf[ck_pos] || ck_b != m_buf[ck_pos + 1])
            {
                m_badChecksums++;
                pos++;  // the real frame may start inside this one
                continue;
            }

        // 3. Valid frame: decode it and step past it
        handleFrame(msg_class, msg_id, m_buf.data() + pos + kHeaderLen, payload_len, out);
        pos += frame_len;
    }

    // Drop consumed bytes; keep any partial frame for the next call
    m_buf.erase(m_buf.begin(), m_buf.begin() + static_cast<std::ptrdiff_t>(pos));
    return out;
}

void UbxParser::handleFrame(uint8_t msg_class, uint8_t msg_id, const uint8_t *payload,
                            size_t payload_len, std::vector<UbxNavPvt> &out)
{
    if (msg_class != kClassNav || msg_id != kIdNavPvt || payload_len < kNavPvtLen)
        {
            return;  // a message we don't decode (yet)
        }

    UbxNavPvt pvt;
    pvt.itow_ms = u4(payload + 0);
    pvt.fix_type = payload[20];
    pvt.gnss_fix_ok = (payload[21] & 0x01) != 0;
    pvt.num_sv = payload[23];
    pvt.lon_deg = i4(payload + 24) * 1e-7;
    pvt.lat_deg = i4(payload + 28) * 1e-7;
    pvt.height_m = i4(payload + 32) * 1e-3;
    pvt.h_acc_m = u4(payload + 40) * 1e-3;
    out.push_back(pvt);
}
