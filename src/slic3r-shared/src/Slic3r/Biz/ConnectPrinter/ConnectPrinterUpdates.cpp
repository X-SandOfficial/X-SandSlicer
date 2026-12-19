#include "Slic3r/Biz/ConnectPrinter/ConnectPrinterUpdates.hpp"

#include "Slic3r/Biz/Platform/PlatformServices.hpp"
#include "Slic3r/Log.hpp"

#include <optional>

namespace Slic3r::Biz::ConnectPrinter {

PollingConnectPrinterUpdates::PollingConnectPrinterUpdates(
    std::chrono::milliseconds interval,
    Sink sink
) :
    m_sink(std::move(sink))
{
    SPDLOG_INFO("Connect printers: polling the list every {} ms", interval.count());
    m_timer = Platform::PlatformServices::instance().timer_queue().set_timer(
        interval,
        [this, lifetime = m_lifetime.token()]()
        {
            if (lifetime.expired() || !m_sink.on_list_changed) {
                return;
            }
            m_sink.on_list_changed();
        },
        true
    );
}

PollingConnectPrinterUpdates::~PollingConnectPrinterUpdates()
{
    m_lifetime.end();
    Platform::TimerQueue& timer_queue = Platform::PlatformServices::instance().timer_queue();
    if (timer_queue.is_timer_running(m_timer)) {
        timer_queue.cancel_timer(m_timer);
    }
    SPDLOG_INFO("Connect printers: polling stopped");
}

} // namespace Slic3r::Biz::ConnectPrinter
