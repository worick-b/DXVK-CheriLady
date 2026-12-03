#pragma once
#include <cstdint>

namespace WorickB {

struct SensorSnapshot {
    float cpuUsage    = 0.0f;
    float gpuUsage    = 0.0f;
    uint64_t ramSysMb = 0;
    uint64_t ramProcMb = 0;
};

class SystemSensors {
public:
    SystemSensors();
    ~SystemSensors();

    SystemSensors(const SystemSensors&) = delete;
    SystemSensors& operator=(const SystemSensors&) = delete;

    [[nodiscard]] SensorSnapshot Poll();

private:
    struct Impl;
    Impl* pImpl = nullptr;
};

} // namespace WorickB
