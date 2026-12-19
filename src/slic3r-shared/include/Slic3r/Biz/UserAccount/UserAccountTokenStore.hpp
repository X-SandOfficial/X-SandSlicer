#pragma once

#include <ctime>
#include <optional>
#include <string>

namespace Slic3r::Biz::UserAccount::TokenStore {

/**
 * @brief The credential of a Connect Local app pairing. Kept in its own store as
 * token|credential_id|expires_at|server_url.
 */
struct ConnectLocalCredential
{
    std::string token;
    std::string credential_id;
    /** @brief Unix time, 0 when unknown. */
    std::time_t expires_at{0};
    /** @brief The server that issued it, normalized (ServiceConfig::connect_local_server_url()). */
    std::string server_url;
};

std::string serialize_connect_local_credential(const ConnectLocalCredential& credential);

/**
 * @brief nullopt for an empty or broken record.
 */
std::optional<ConnectLocalCredential> parse_connect_local_credential(const std::string& record);

bool save_connect_local_credential(const ConnectLocalCredential& credential);

enum class StoreReadStatus
{
    /** @brief A usable record was read. */
    Ok,
    /** @brief The store holds no record (or a broken one). */
    Empty,
    /** @brief The store could not be read: nothing is known about its content. */
    Error,
};

struct ConnectLocalCredentialRead
{
    StoreReadStatus status{StoreReadStatus::Empty};
    /** @brief Set exactly when status is Ok. */
    std::optional<ConnectLocalCredential> credential;
};

/**
 * @brief Reads the Connect Local store, telling an empty store from one that cannot be read.
 */
ConnectLocalCredentialRead read_connect_local_credential();

void clear_connect_local_credential();
}