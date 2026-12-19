#include "Slic3r/App/ConnectServiceName.hpp"

#include "Slic3r/Biz/I18N/I18N.hpp"

namespace Slic3r::App {

std::string connect_service_name()
{
    // TRN The self-hosted Prusa Connect Local server, wherever the Connect service is named.
    return Biz::_u8L("Prusa Connect (local)");
}

} // namespace Slic3r::App
