#pragma once
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <vector>

namespace askp::live {
// Message-thread only. No sampling from the audio callback, no audio data,
// endpoint names, paths or plugin blobs. No disk IO during capture.
class HardwareQualificationTrace final
{
public:
    struct Row
    {
        double elapsedMs = 0, rate = 0;
        std::uint64_t epoch = 0, profileCount = 0, telemetryDrops = 0;
        std::uint32_t heartbeat = 0;
        int block = 0, misses = 0, dropouts = 0, retries = 0;
        bool running = false, asio = false, enabled = false, live = false;
        bool recoveryPending = false, callbackBusy = false, telemetryValid = false;
        bool pcEnabled = false, pcRunning = false, pcPrimed = false, pcLoopBlocked = false;
        bool bcRunning = false, bcPrimed = false, auxRunning = false, auxPrimed = false;
        int pcBuffered = 0, pcUnder = 0, pcOver = 0;
        int bcBuffered = 0, bcPadding = 0, bcUnder = 0, bcOver = 0, bcReconnects = 0;
        int auxUnder = 0, auxOver = 0;
        int loadedMask = 0, enabledMask = 0;
        float cpu = 0, p95 = 0, p99 = 0, maximum = 0, broadcastGain = 0;
        double pcPpm = 0, bcPpm = 0, auxPpm = 0, bcRate = 0;
    };
    static constexpr std::size_t capacity = 14401; // 2h at 500ms + initial row.
    bool start()
    {
        if (recording || ! rows.empty()) return false;
        try { rows.reserve (capacity); } catch (...) { return false; }
        full = false;
        origin = std::chrono::steady_clock::now();
        recording = true;
        return true;
    }
    void append (Row row)
    {
        if (! recording) return;
        row.elapsedMs = std::chrono::duration<double, std::milli>
            (std::chrono::steady_clock::now() - origin).count();
        rows.push_back (row);
        if (rows.size() >= capacity) { recording = false; full = true; }
    }
    void stop() noexcept { recording = false; }
    bool active() const noexcept { return recording; }
    bool hasData() const noexcept { return ! rows.empty(); }
    std::size_t size() const noexcept { return rows.size(); }
    bool saturated() const noexcept { return full; }
    void discard() noexcept { recording = false; rows.clear(); full = false; }
    std::string csv (const std::string& commit) const
    {
        std::ostringstream out;
        out.imbue (std::locale::classic());
        out << "# sc220_hardware_trace_v1,commit=" << commit
            << ",capacity_reached=" << full << '\n';
        out << "elapsed_ms,device_epoch,heartbeat,profile_count,rate_hz,block_frames,running,asio,engine_enabled,go_live,"
               "recovery_pending,callback_busy,retries,deadline_misses,dropouts,cpu_pct,p95_pct,p99_pct,max_pct,"
               "telemetry_valid,telemetry_drops,pc_enabled,pc_running,pc_primed,pc_loop_blocked,pc_buffer_frames,pc_underflows,pc_overflows,pc_ppm,"
               "bc_running,bc_primed,bc_rate_hz,bc_buffer_frames,bc_padding_frames,bc_underflows,bc_overflows,bc_reconnects,bc_ppm,bc_gain_db,"
               "aux_running,aux_primed,aux_underflows,aux_overflows,aux_ppm,fx_loaded_mask,fx_enabled_mask\n";
        out << std::fixed << std::setprecision (3);
        for (const auto& r : rows)
            out << r.elapsedMs << ',' << r.epoch << ',' << r.heartbeat << ',' << r.profileCount
                << ',' << r.rate << ',' << r.block << ',' << r.running << ',' << r.asio << ',' << r.enabled
                << ',' << r.live << ',' << r.recoveryPending << ',' << r.callbackBusy << ',' << r.retries
                << ',' << r.misses << ',' << r.dropouts << ',' << r.cpu << ',' << r.p95 << ',' << r.p99
                << ',' << r.maximum << ',' << r.telemetryValid << ',' << r.telemetryDrops
                << ',' << r.pcEnabled << ',' << r.pcRunning << ',' << r.pcPrimed << ',' << r.pcLoopBlocked
                << ',' << r.pcBuffered << ',' << r.pcUnder << ',' << r.pcOver << ',' << r.pcPpm
                << ',' << r.bcRunning << ',' << r.bcPrimed << ',' << r.bcRate << ',' << r.bcBuffered
                << ',' << r.bcPadding << ',' << r.bcUnder << ',' << r.bcOver << ',' << r.bcReconnects
                << ',' << r.bcPpm << ',' << r.broadcastGain << ',' << r.auxRunning << ',' << r.auxPrimed
                << ',' << r.auxUnder << ',' << r.auxOver << ',' << r.auxPpm << ',' << r.loadedMask
                << ',' << r.enabledMask << '\n';
        return out.str();
    }
private:
    std::vector<Row> rows;
    std::chrono::steady_clock::time_point origin;
    bool recording = false, full = false;
};
}
