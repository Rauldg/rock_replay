#pragma once

#include <boost/program_options.hpp>
#include <boost/tokenizer.hpp>
#include <boost/optional.hpp>

class ArgParser
{
public:
    /**
     * @brief Parses the command line arguments.
     *
     * @param argc: Argument counter.
     * @param argv: Argument values.
     * @return bool True if all positional argument requirements are met, false otherwise.
     */
    bool parseArguments(int argc, char* argv[]);

    std::string prefix;
    std::vector<std::string> whiteListTokens;
    std::vector<std::string> fileNames;
    std::map<std::string, std::string> renamings;
    bool headless = false;
    bool no_exit = false;
    bool quiet = false;
    float speed = 1.;

    // Window of the replay. Times are seconds from the first sample of the replayed files, indices are sample indices.
    // A bound is given either as time or as index. Without bounds the whole log is replayed.
    boost::optional<double> startTime;
    boost::optional<double> endTime;
    boost::optional<uint64_t> startIndex;
    boost::optional<uint64_t> endIndex;

private:
    bool parseWindow(const boost::program_options::variables_map& vm);

    std::string whiteListInput;
    std::vector<std::string> renamingInput;
    std::vector<std::string> fileArgs;
};
