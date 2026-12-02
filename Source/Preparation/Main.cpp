#include <Execuseme/Preparation/HelperImage.h>

#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace Execuseme::Preparation
{
    std::vector<std::byte> ReadFile(const std::filesystem::path& path)
    {
        auto stream = std::ifstream(path, std::ios::binary | std::ios::ate);
        if (!stream)
            throw std::runtime_error("Input file open failed");

        const auto size = stream.tellg();
        if (size < 0)
            throw std::runtime_error("Input file size failed");

        auto bytes = std::vector<std::byte>(static_cast<std::size_t>(size));
        stream.seekg(0);
        if (!stream.read(reinterpret_cast<char*>(bytes.data()), size))
            throw std::runtime_error("Input file read failed");

        return bytes;
    }
}

int main(int argumentCount, char** arguments)
{
    if (argumentCount < 4)
    {
        std::cerr << "Usage: ExecusemePrepareHelpers input output-directory export...\n";
        return 2;
    }

    try
    {
        const auto image = Execuseme::Preparation::HelperImage(Execuseme::Preparation::ReadFile(arguments[1]));
        const auto outputDirectory = std::filesystem::path(arguments[2]);
        std::filesystem::create_directories(outputDirectory);
        for (int argumentIndex = 3; argumentIndex < argumentCount; ++argumentIndex)
        {
            const auto exportName = std::string(arguments[argumentIndex]);
            if (exportName.find_first_of("/\\:") != std::string::npos || exportName == "." || exportName == "..")
                throw std::runtime_error("Invalid helper output name");

            const auto bytes = image.Extract(exportName);
            auto stream = std::ofstream(outputDirectory / (exportName + ".bin"), std::ios::binary);
            if (!stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())))
                throw std::runtime_error("Helper output write failed");

            stream.close();
            if (!stream)
                throw std::runtime_error("Helper output close failed");

            std::cout << std::format("{:40s}: 0x{:x}\n", exportName, bytes.size());
        }
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
