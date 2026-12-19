#pragma once

#include <boost/filesystem/path.hpp>
#include <memory>
#include <string>

namespace Slic3r::Biz::FileDownloader {


struct FileDownloaderTag
{
    virtual  ~FileDownloaderTag() = default;
};

using FileDownloaderTagPtr = std::shared_ptr<FileDownloaderTag>;

struct PluginFileDownloaderTag : FileDownloaderTag
{
    std::string plugin_id;
    std::string version;
};

struct FileDownloaderJobProgressPayload
{
    size_t download_id;
    std::string filename;
    boost::filesystem::path final_path;
    size_t total_files;
    FileDownloaderTagPtr tag;
};

struct FileDownloaderJobInput
{
    std::string file_name;
    std::string file_url;
    std::string project_name;
    std::string image_url;
    
    FileDownloaderJobInput() = default; 
    ~FileDownloaderJobInput() = default;
    FileDownloaderJobInput(const FileDownloaderJobInput& other) = default; 
    FileDownloaderJobInput& operator=(const FileDownloaderJobInput& other) = default;
    FileDownloaderJobInput(FileDownloaderJobInput&& other) = default;
    FileDownloaderJobInput& operator=(FileDownloaderJobInput&& other) = default;
};

struct FileDownloaderMultiTicket
{
    std::vector<FileDownloaderJobInput> jobs;
    FileDownloaderTagPtr tag;
};

struct FileDownloaderJobData
{
    // Input
    FileDownloaderJobInput input_data;
    const size_t id;
    boost::filesystem::path dest_folder;
    double percent_from;
    double percent_to;
    size_t total_files;
    FileDownloaderTagPtr tag;
    // Runtime
    boost::filesystem::path tmp_path;
    size_t written{0};
    size_t absolute_size{0};
    bool stopped{false};
    bool paused{false};
    bool finished{false};
};

struct MultiFileDownloaderJobData
{
    std::vector<FileDownloaderJobData> data;
    FileDownloaderTagPtr tag;
};

} // namespace Slic3r::Biz::FileDownloader