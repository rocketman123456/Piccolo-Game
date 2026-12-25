#include "editor_job.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"
#include <chrono>
#include <fstream>
#ifdef _WIN32
#include <process.h>
#else
#include <cerrno>
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
#endif
#ifndef PICCOLO_ASSET_PYTHON
#define PICCOLO_ASSET_PYTHON "python3"
#endif

namespace Narusaka
{
    namespace fs = std::filesystem;

    Json readAssetJson(const fs::path& path)
    {
        std::ifstream input(path);
        std::string error;
        return Json::parse(std::string(std::istreambuf_iterator<char>(input), {}), error);
    }

    static bool execute(const fs::path& script, const fs::path& job)
    {
        const fs::path python = PICCOLO_ASSET_PYTHON;
#ifdef _WIN32
        return _wspawnlp(_P_WAIT, python.c_str(), python.c_str(), L"-B", script.c_str(), job.c_str(), nullptr) == 0;
#else
        std::string program = python.string(), tool = script.string(), folder = job.string(), flag = "-B";
        char* args[] = {program.data(), flag.data(), tool.data(), folder.data(), nullptr};
        pid_t pid;
        if (posix_spawnp(&pid, program.c_str(), nullptr, nullptr, args, environ) != 0) return false;
        int status;
        pid_t result;
        do { result = waitpid(pid, &status, 0); } while (result == -1 && errno == EINTR);
        return result == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
    }

    Json runEditorJob(const fs::path& script, Json::object request, std::string& error)
    {
        std::error_code ec;
        const auto job = fs::temp_directory_path(ec) /
                         ("piccolo-asset-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        if (ec || !fs::create_directory(job, ec))
        {
            error = "无法创建临时目录";
            return {};
        }
        request["runtime"] = Piccolo::g_runtime_global_context.m_config_manager->getAssetFolder().generic_string();
        Json result;
        if (Piccolo::AssetManager::writeJson(job / "request.json", Json(std::move(request)).dump()) && execute(script, job))
            result = readAssetJson(job / "result.json");
        fs::remove_all(job, ec);
        error = result.is_object() ? result["error"].string_value() : "无法生成资产，请检查 Python 3 和项目工具路径。";
        return result;
    }
}
