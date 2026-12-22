#include "ArgParser.hpp"

#include "LogFileHelper.hpp"

#include <boost/algorithm/string.hpp>
#include <cstdlib>
#include <iostream>

bool ArgParser::parseArguments(int argc, char* argv[])
{
    using namespace boost::program_options;

    options_description desc(
        "Usage: rock-replay2 {logfile|*}.log or folder.\nLogging can be controlled via base-logging variables.\nAvailable options");

    desc.add_options()
        ("help", "show this message")
        ("prefix", value<std::string>(&prefix), "add prefix to all tasks")
        ("whitelist", value<std::string>(&whiteListInput),"comma-separated list of regular expressions to filter streams")
        ("headless", bool_switch(&headless), "only use the cli")
        ("no-exit", bool_switch(&no_exit), "keep running when replay is finished, only relevant in headless mode")
        ("speed", value<float>(&speed),
         "replay speed factor, 1 is real time; only relevant in headless mode. Default: environment variable ROCK_REPLAY_SPEED, or 1")
        ("start", value<double>(),
         "start of the replay in seconds from the first sample. Default: environment variable ROCK_REPLAY_START")
        ("end", value<double>(),
         "end of the replay in seconds from the first sample. Default: environment variable ROCK_REPLAY_END")
        ("start-index", value<uint64_t>(), "index of the first sample to replay")
        ("end-index", value<uint64_t>(), "index of the last sample to replay")
        ("rename", value<std::vector<std::string>>(&renamingInput), "rename task, e.g. trajectory_follower:traj_follower")
        ("log-files", value<std::vector<std::string>>(&fileArgs), "log files")
        ("quiet", bool_switch(&quiet), "Don't print verbose status updates to stdout");

    positional_options_description p;
    p.add("log-files", -1);

    variables_map vm;
    store(command_line_parser(argc, argv).options(desc).positional(p).run(), vm);
    notify(vm);

    fileNames = LogFileHelper::parseFileNames(fileArgs);
    if(vm.count("help") || !vm.count("log-files") || fileNames.empty())
    {
        std::cout << desc << std::endl;
        return false;
    }

    const char* speedFromEnv = std::getenv("ROCK_REPLAY_SPEED");
    if(!vm.count("speed") && speedFromEnv && *speedFromEnv)
    {
        // strtof returns 0 if there is no number, which is refused below
        speed = std::strtof(speedFromEnv, nullptr);
    }

    if(!(speed > 0))
    {
        std::cerr << "the replay speed has to be greater than 0" << std::endl;
        return false;
    }

    if(!parseWindow(vm))
    {
        return false;
    }

    if(vm.count("whitelist"))
    {
        boost::tokenizer<boost::char_separator<char>> tokens(whiteListInput, boost::char_separator<char>(","));
        whiteListTokens.assign(tokens.begin(), tokens.end());
    }

    if(vm.count("rename"))
    {
        for(const auto& renaming : renamingInput)
        {
            std::vector<std::string> splits;
            boost::split(splits, renaming, boost::is_any_of(":"));

            if(splits.size() == 2)
            {
                renamings.emplace(splits[0], splits[1]);
            }
        }
    }

    return true;
}

static bool readSeconds(const boost::program_options::variables_map& vm, const char* option, const char* variable, boost::optional<double>& result)
{
    if(vm.count(option))
    {
        result = vm[option].as<double>();
    }
    else if(const char* fromEnv = std::getenv(variable))
    {
        if(*fromEnv)
        {
            char* end = nullptr;
            const double value = std::strtod(fromEnv, &end);
            if(end == fromEnv || *end)
            {
                std::cerr << variable << " has to be a number of seconds, got '" << fromEnv << "'" << std::endl;
                return false;
            }
            result = value;
        }
    }
    if(result && !(*result >= 0))
    {
        std::cerr << "--" << option << " has to be 0 or more seconds" << std::endl;
        return false;
    }
    return true;
}

bool ArgParser::parseWindow(const boost::program_options::variables_map& vm)
{
    if(vm.count("start-index"))
    {
        startIndex = vm["start-index"].as<uint64_t>();
    }
    if(vm.count("end-index"))
    {
        endIndex = vm["end-index"].as<uint64_t>();
    }
    // An index on the command line wins over a time from the environment, as an option wins over the environment
    if(!startIndex && !readSeconds(vm, "start", "ROCK_REPLAY_START", startTime))
    {
        return false;
    }
    if(!endIndex && !readSeconds(vm, "end", "ROCK_REPLAY_END", endTime))
    {
        return false;
    }
    if((vm.count("start") && startIndex) || (vm.count("end") && endIndex))
    {
        std::cerr << "a bound of the replay is given either as time or as index, not both" << std::endl;
        return false;
    }
    if((startTime && endTime && *endTime <= *startTime) || (startIndex && endIndex && *endIndex < *startIndex))
    {
        std::cerr << "the end of the replay has to come after its start" << std::endl;
        return false;
    }
    return true;
}
