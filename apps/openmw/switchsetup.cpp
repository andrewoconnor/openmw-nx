#include "switchsetup.hpp"

#ifdef __SWITCH__

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

#include <components/debug/debuglog.hpp>
#include <components/platform/switch.hpp>
#include <components/toutf8/toutf8.hpp>

#include "../mwiniimporter/importer.hpp"

namespace OMW
{
    namespace
    {
        std::filesystem::path findGameFolder(const std::filesystem::path& root)
        {
            std::error_code ec;
            for (const auto& entry : std::filesystem::directory_iterator(root, ec))
            {
                if (!entry.is_directory(ec))
                    continue;
                if (std::filesystem::exists(entry.path() / "Data Files" / "Morrowind.esm", ec))
                    return entry.path();
            }
            return {};
        }
    }

    void prepareSwitchConfiguration()
    {
        const std::filesystem::path& root = Platform::Switch::getApplicationDirectory();
        const std::filesystem::path configFile = root / "config" / "openmw.cfg";

        MwIniImporter::multistrmap cfg;
        if (std::filesystem::exists(configFile))
            cfg = MwIniImporter::loadCfgFile(configFile);

        // Already set up, or brought over from another OpenMW installation.
        if (cfg.contains("content"))
            return;

        std::filesystem::path dataDir = root / "data";
        std::filesystem::path gameFolder;
        if (!std::filesystem::exists(dataDir / "Morrowind.esm"))
        {
            gameFolder = findGameFolder(root);
            if (gameFolder.empty())
                throw std::runtime_error(
                    "Morrowind.esm was not found.\n\nCopy everything in Morrowind's "
                    "\"Data Files\" folder to sdmc:"
                    + (root / "data").string() + ", and Morrowind.ini to sdmc:" + root.string()
                    + ", then start OpenMW again.");
            dataDir = gameFolder / "Data Files";
            cfg["data"].push_back("\"" + dataDir.string() + "\"");
        }

        std::filesystem::path iniFile;
        for (const std::filesystem::path& candidate :
            { root / "Morrowind.ini", dataDir / "Morrowind.ini", gameFolder / "Morrowind.ini" })
        {
            if (std::filesystem::exists(candidate))
            {
                iniFile = candidate;
                break;
            }
        }
        if (iniFile.empty())
            throw std::runtime_error("Morrowind.ini was not found.\n\nCopy Morrowind.ini from your Morrowind "
                                     "folder to sdmc:"
                + root.string() + " and start OpenMW again.");

        Log(Debug::Info) << "First start: writing " << configFile << " from " << iniFile;

        if (!cfg.contains("encoding"))
            cfg["encoding"] = { "win1252" };

        MwIniImporter importer;
        importer.setInputEncoding(ToUTF8::calculateEncoding(cfg["encoding"].back()));

        MwIniImporter::multistrmap ini = importer.loadIniFile(iniFile);

        ini.erase("Fonts:Font 0");
        ini.erase("Fonts:Font 1");
        ini.erase("Fonts:Font 2");

        importer.merge(cfg, ini);
        importer.mergeFallback(cfg, ini);

        cfg.erase("fallback-archive");
        for (const std::string name : { "Morrowind", "Tribunal", "Bloodmoon" })
        {
            if (std::filesystem::exists(dataDir / (name + ".esm")))
                cfg["content"].push_back(name + ".esm");
            if (std::filesystem::exists(dataDir / (name + ".bsa")))
                cfg["fallback-archive"].push_back(name + ".bsa");
        }

        std::filesystem::create_directories(configFile.parent_path());
        std::ofstream stream(configFile);
        MwIniImporter::writeToFile(stream, cfg);
        if (!stream)
            throw std::runtime_error("Failed to write sdmc:" + configFile.string());
    }
}

#endif
