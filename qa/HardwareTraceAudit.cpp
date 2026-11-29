#include "live/HardwareQualificationTrace.h"
#include <algorithm>
#include <iostream>
#include <sstream>
int main()
{
    using Trace = askp::live::HardwareQualificationTrace;
    Trace trace;
    if (trace.hasData() || ! trace.start() || trace.start()) return 1;
    Trace::Row r;
    r.epoch = 9; r.heartbeat = 123; r.p99 = 42.5f; r.rate = 48000; r.block = 128;
    r.live = true; r.loadedMask = 63; r.enabledMask = 21;
    for (std::size_t i = 0; i < Trace::capacity + 50; ++i) trace.append (r);
    if (trace.active() || ! trace.saturated() || trace.size() != Trace::capacity || trace.start()) return 2;
    const auto csv = trace.csv ("test-commit");
    if (csv.find ("commit=test-commit,capacity_reached=1") == std::string::npos
        || csv.find ("42.500") == std::string::npos) return 3;
    std::istringstream lines (csv);
    std::string line;
    std::getline (lines, line); std::getline (lines, line);
    const auto fields = std::count (line.begin(), line.end(), ',');
    std::size_t count = 0;
    double previous = -1;
    while (std::getline (lines, line))
    {
        if (std::count (line.begin(), line.end(), ',') != fields) return 4;
        const double time = std::stod (line);
        if (time < previous) return 5;
        previous = time; ++count;
    }
    if (count != Trace::capacity || fields != 45) return 6;
    trace.discard();
    if (trace.hasData() || trace.saturated() || ! trace.start()) return 7;
    trace.append (r); trace.stop(); trace.append (r);
    if (trace.size() != 1 || trace.active()) return 8;
    std::cout << "PASS: P24 trace bounded capacity, monotonic timestamps, CSV field contract and restart\n";
}
