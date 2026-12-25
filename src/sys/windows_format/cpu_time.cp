// Source: bun-v1.5.0 src/sys/windows_format/cpu_time.rs | Eco: standalone
//! CPU times, which Windows reports in 100 ns ticks.

const TICKS_PER_US: u64 = 10;
const TICKS_PER_MS: u64 = 10_000;

/// `SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION`.
@c pub struct ProcessorTicks {
    idle: u64 = 0,
    /// Includes `idle`.
    kernel: u64 = 0,
    user: u64 = 0,
    dpc: u64 = 0,
    interrupt: u64 = 0,
    interrupt_count: u32 = 0,

    static fn default(): ProcessorTicks {
        return ProcessorTicks{
            idle: 0,
            kernel: 0,
            user: 0,
            dpc: 0,
            interrupt: 0,
            interrupt_count: 0,
        };
    }
}

@assertLayout(ProcessorTicks, 48);

/// In milliseconds.
pub struct ProcessorTimes {
    user: u64,
    sys: u64,
    idle: u64,
    irq: u64,

    static fn fromTicks(ticks: ProcessorTicks): ProcessorTimes {
        const sys_ticks = if (ticks.kernel >= ticks.idle) ticks.kernel - ticks.idle else 0;
        return ProcessorTimes{
            user: ticks.user / TICKS_PER_MS,
            sys: sys_ticks / TICKS_PER_MS,
            idle: ticks.idle / TICKS_PER_MS,
            irq: ticks.interrupt / TICKS_PER_MS,
        };
    }

    fn eql(other: ProcessorTimes): bool {
        return _.user == other.user &&
            _.sys == other.sys &&
            _.idle == other.idle &&
            _.irq == other.irq;
    }
}

/// In microseconds.
@c pub struct CpuUsage {
    user: u64,
    system: u64,

    static fn fromTicks(user: u64, kernel: u64): CpuUsage {
        return CpuUsage{
            user: user / TICKS_PER_US,
            system: kernel / TICKS_PER_US,
        };
    }

    fn eql(other: CpuUsage): bool {
        return _.user == other.user && _.system == other.system;
    }
}

@assertLayout(CpuUsage, 16);
