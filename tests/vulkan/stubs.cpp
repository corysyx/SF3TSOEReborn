// Stand-ins for the parts of the toolkit that the upload path doesn't touch: the log goes to the screen, settings have one fixed answer.
#include <memory>
#include <spdlog/sinks/stdout_sinks.h>
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ui/renderdoc_api.h>
#include <rex/ui/vulkan/presenter.h>
namespace rex {
static std::shared_ptr<spdlog::logger> Log() { static auto log = spdlog::stdout_logger_mt("run"); return log; }
LogCategoryId RegisterLogCategory(const char*) { return LogCategoryId{0}; }
spdlog::logger* GetLoggerRaw(LogCategoryId) { return Log().get(); }
std::shared_ptr<spdlog::logger> GetLogger(LogCategoryId) { return Log(); }
std::shared_ptr<spdlog::logger> GetLogger() { return Log(); }
namespace cvar {
std::optional<size_t> RegisterFlag(FlagEntry) { return 0; }
void UnregisterFlag(std::string_view) {}
void FlagRegistrar::apply_(std::function<void(FlagEntry&)>) {}
std::string GetFlagByName(std::string_view name) { return name == "gpu_backend" ? "vulkan" : ""; }
}
namespace ui {
std::unique_ptr<RenderDocAPI> RenderDocAPI::CreateIfConnected() { return nullptr; }
RenderDocAPI::~RenderDocAPI() {}
namespace vulkan {
Surface::TypeFlags VulkanPresenter::GetSurfaceTypesSupportedByInstance(const VulkanInstance::Extensions&) { return 0; }
}}}
