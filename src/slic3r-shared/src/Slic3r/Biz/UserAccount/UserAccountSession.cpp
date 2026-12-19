#include "Slic3r/Biz/UserAccount/UserAccountSession.hpp"

#include "Slic3r/Biz/UserAccount/UserAccountTokenLog.hpp"
#include "Slic3r/Log.hpp"

#include "fmt/format.h"
#include <nlohmann/json.hpp>

#include "Slic3r/LegacyFormat.hpp"

namespace Slic3r::Biz::UserAccount {

namespace {

/// A stop request cannot wake the wait (JThread has no stop callbacks), so it is polled.
constexpr std::chrono::milliseconds k_stop_poll_interval{100};

std::string oauth_error_code(const std::string& body)
{
    try {
        nlohmann::json j = nlohmann::json::parse(body);
        if (j.contains("error") && j["error"].is_string()) {
            return j["error"].get<std::string>();
        }
    } catch (const nlohmann::json::exception&) {
        return "[unparsable response]";
    }
    return "[no error field]";
}

} // namespace

UserAccountSession::UserAccountSession(Platform::IMainThreadDispatcher& dispatcher) :
    UserAccountSessionDispatchBase{dispatcher}
{}

void UserAccountSession::set_tokens(const std::string& access_token, const std::string& refresh_token, const std::string& shared_session_key, long long expires_in)
{
    if (access_token.empty()) {
        SPDLOG_WARN("{} access_token empty!", __func__);
    } else {
        SPDLOG_INFO("{} access_token: {}", __func__, token_log_fingerprint(access_token));
    }

    {
        std::lock_guard<std::mutex> lock(m_credentials_mutex);
        m_access_token       = access_token;
        m_refresh_token      = refresh_token;
        m_shared_session_key = shared_session_key;
        m_next_token_timeout = /*std::time(nullptr) +*/ expires_in;
    }
    m_credentials_cv.notify_all();
    if (!access_token.empty()) {
        long long exp = expires_in - std::time(nullptr);
    }
}

std::string UserAccountSession::wait_for_access_token(
    std::chrono::milliseconds timeout,
    JThread::StopToken stop_token
)
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    const auto settled  = [this]
    {
        if (m_shutting_down) {
            return true;
        }
        if (m_access_token.empty()) {
            return m_refresh_token.empty();
        }
        return m_next_token_timeout > std::time(nullptr);
    };

    std::unique_lock<std::mutex> lock(m_credentials_mutex);
    ++m_token_waiters;
    while (!settled() && !stop_token.stop_requested()) {
        const auto now = std::chrono::steady_clock::now();
        if (now >= deadline) {
            break;
        }
        m_credentials_cv.wait_until(lock, std::min(deadline, now + k_stop_poll_interval));
    }
    --m_token_waiters;
    std::string access_token = m_access_token;
    m_credentials_cv.notify_all();
    return access_token;
}

void UserAccountSession::do_clear(bool notify_owner)
{
    // Invalidate any request that was already in flight or queued when we logged out, so a
    // refresh/code-exchange that completes afterwards cannot write tokens or log us back in.
    ++m_session_epoch;
    {
        std::lock_guard<std::mutex> lock(m_session_mutex);
        m_global_cancel              = true;
        m_cancel_ends_at_next_action = true;
        m_priority_action_queue.clear();
        m_action_queue = {};
    }
    {
        std::lock_guard<std::mutex> lock(m_credentials_mutex);
        m_access_token.clear();
        m_refresh_token.clear();
        m_shared_session_key.clear();
    }
    m_credentials_cv.notify_all();
    {
        std::lock_guard<std::mutex> lock(m_session_mutex);
        m_processing_enabled = false;
    }
    dispatch_logged_out(notify_owner, m_has_username.exchange(false));
}

void UserAccountSession::stop()
{
    m_shutting_down = true;
    m_global_cancel = true;
    cancel_queue();
    {
        std::lock_guard<std::mutex> lock(m_session_mutex);
        m_processing_enabled = false;
    }
    std::unique_lock<std::mutex> lock(m_credentials_mutex);
    m_credentials_cv.notify_all();
    m_credentials_cv.wait(lock, [this] { return m_token_waiters == 0; });
}

void UserAccountSession::process_action_queue()
{
    if (m_shutting_down) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(m_session_mutex);
        if (!m_processing_enabled) {
            return;
        }
        SPDLOG_DEBUG("action queue: {} {}", m_priority_action_queue.size(), m_action_queue.size());
    }
    m_global_cancel = false;
    process_action_queue_inner();
}

void UserAccountSession::process_action_queue_inner()
{
    if (m_shutting_down) {
        return;
    }
    bool call_priority = false;
    bool call_standard = false;
    ActionQueueData selected_data;
    {
        std::lock_guard<std::mutex> lock(m_session_mutex);
        if (std::exchange(m_cancel_ends_at_next_action, false)) {
            m_global_cancel = false;
        }

        // priority queue works even when tokens are empty or broken
        if (!m_priority_action_queue.empty()) {
            // Do a copy here even its costly. We need to get data outside m_session_mutex protected code to perform background operation over it.
            selected_data = m_priority_action_queue.front();
            m_priority_action_queue.pop_front();
            call_priority = true;
        } else if (this->is_initialized() && !m_action_queue.empty()) {
            // regular queue has to wait until priority fills tokens
            // Do a copy here even its costly. We need to get data outside m_session_mutex protected code to perform background operation over it.
            selected_data = m_action_queue.front();
            m_action_queue.pop();
            call_standard = true;
        }
    }
    if (call_priority || call_standard) {
        bool use_token = m_actions[selected_data.action_id]->get_requires_auth_token();
        m_actions[selected_data.action_id]->perform(
            this,
            use_token ? get_access_token() : std::string(),
            std::move(selected_data),
            m_global_cancel
        );
        process_action_queue_inner();
    }
}

void UserAccountSession::enqueue_action(ActionQueueData&& action)
{
    if (m_shutting_down) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(m_session_mutex);
        enqueue_action_inner(std::move(action));
    }
}

void UserAccountSession::enqueue_priority_action(ActionQueueData&& action)
{
    if (m_shutting_down) {
        return;
    }
    std::lock_guard<std::mutex> lock(m_session_mutex);
    m_processing_enabled = true;
    m_priority_action_queue.push_back(std::move(action));
}

void UserAccountSession::cancel_queue()
{
    {
        std::lock_guard<std::mutex> lock(m_session_mutex);
        m_priority_action_queue.clear();
        while (!m_action_queue.empty()) {
            m_action_queue.pop();
        }
    }
}

} // namespace Slic3r::Biz::UserAccount
