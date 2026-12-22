#include "ArgParser.hpp"

#include <boost/test/unit_test.hpp>

void createCommandLineArgs(char* result[], const std::vector<std::string>& args)
{
    for(size_t i = 0; i < args.size(); i++)
    {
        result[i] = (char*) args[i].c_str();
    }

    result[args.size()] = NULL;
}

BOOST_AUTO_TEST_CASE(TestHelpOutput)
{
    ArgParser argParser;

    const std::vector<std::string> args = {"test"};
    char* argsResult[args.size() + 1];
    createCommandLineArgs(argsResult, args);

    BOOST_TEST(!argParser.parseArguments(args.size(), argsResult));
}

BOOST_AUTO_TEST_CASE(TestWhitelist)
{
    ArgParser argParser;

    const std::vector<std::string> args = {"test", "--whitelist", "trajectory,bar", "../logs/"};
    char* argsResult[args.size() + 1];
    createCommandLineArgs(argsResult, args);

    bool result = argParser.parseArguments(args.size(), argsResult);

    BOOST_TEST(result);
    BOOST_TEST(argParser.whiteListTokens.size() == 2);
    BOOST_TEST(argParser.whiteListTokens[0] == "trajectory");
    BOOST_TEST(argParser.whiteListTokens[1] == "bar");
}

BOOST_AUTO_TEST_CASE(TestSpeed)
{
    const auto parse = [](ArgParser& argParser, const std::vector<std::string>& args) {
        std::vector<char*> argsResult(args.size() + 1);
        createCommandLineArgs(argsResult.data(), args);
        return argParser.parseArguments(args.size(), argsResult.data());
    };
    unsetenv("ROCK_REPLAY_SPEED");

    ArgParser byDefault;
    BOOST_TEST(parse(byDefault, {"test", "../logs/"}));
    BOOST_TEST(byDefault.speed == 1.f);

    setenv("ROCK_REPLAY_SPEED", "0.5", 1);
    ArgParser fromEnvironment;
    BOOST_TEST(parse(fromEnvironment, {"test", "../logs/"}));
    BOOST_TEST(fromEnvironment.speed == 0.5f);

    ArgParser optionWins;
    BOOST_TEST(parse(optionWins, {"test", "--speed", "0.2", "../logs/"}));
    BOOST_TEST(optionWins.speed == 0.2f);

    setenv("ROCK_REPLAY_SPEED", "fast", 1);
    ArgParser invalid;
    BOOST_TEST(!parse(invalid, {"test", "../logs/"}));
    unsetenv("ROCK_REPLAY_SPEED");
}

BOOST_AUTO_TEST_CASE(TestWindow)
{
    const auto parse = [](ArgParser& argParser, const std::vector<std::string>& args) {
        std::vector<char*> argsResult(args.size() + 1);
        createCommandLineArgs(argsResult.data(), args);
        return argParser.parseArguments(args.size(), argsResult.data());
    };
    unsetenv("ROCK_REPLAY_START");
    unsetenv("ROCK_REPLAY_END");

    ArgParser none;
    BOOST_TEST(parse(none, {"test", "../logs/"}));
    BOOST_TEST(!none.startTime);
    BOOST_TEST(!none.endTime);
    BOOST_TEST(!none.startIndex);
    BOOST_TEST(!none.endIndex);

    ArgParser times;
    BOOST_TEST(parse(times, {"test", "--start", "1.5", "--end", "245", "../logs/"}));
    BOOST_TEST(*times.startTime == 1.5);
    BOOST_TEST(*times.endTime == 245.);

    ArgParser indices;
    BOOST_TEST(parse(indices, {"test", "--start-index", "10", "--end-index", "20", "../logs/"}));
    BOOST_TEST(*indices.startIndex == 10u);
    BOOST_TEST(*indices.endIndex == 20u);
    BOOST_TEST(!indices.startTime);

    ArgParser both;
    BOOST_TEST(!parse(both, {"test", "--start", "1", "--start-index", "10", "../logs/"}));
    ArgParser inverted;
    BOOST_TEST(!parse(inverted, {"test", "--start", "10", "--end", "5", "../logs/"}));
    ArgParser invertedIndices;
    BOOST_TEST(!parse(invertedIndices, {"test", "--start-index", "10", "--end-index", "5", "../logs/"}));
    ArgParser negative;
    BOOST_TEST(!parse(negative, {"test", "--start", "-1", "../logs/"}));

    setenv("ROCK_REPLAY_START", "3", 1);
    setenv("ROCK_REPLAY_END", "30", 1);
    ArgParser fromEnvironment;
    BOOST_TEST(parse(fromEnvironment, {"test", "../logs/"}));
    BOOST_TEST(*fromEnvironment.startTime == 3.);
    BOOST_TEST(*fromEnvironment.endTime == 30.);

    ArgParser optionWins;
    BOOST_TEST(parse(optionWins, {"test", "--start", "4", "--end-index", "100", "../logs/"}));
    BOOST_TEST(*optionWins.startTime == 4.);
    BOOST_TEST(*optionWins.endIndex == 100u);
    BOOST_TEST(!optionWins.endTime);

    setenv("ROCK_REPLAY_END", "later", 1);
    ArgParser invalid;
    BOOST_TEST(!parse(invalid, {"test", "../logs/"}));
    unsetenv("ROCK_REPLAY_START");
    unsetenv("ROCK_REPLAY_END");
}

BOOST_AUTO_TEST_CASE(TestRenaming)
{
    ArgParser argParser;

    const std::vector<std::string> args = {"test", "--rename", "foo:bar", "../logs/"};
    char* argsResult[args.size() + 1];
    createCommandLineArgs(argsResult, args);

    bool result = argParser.parseArguments(args.size(), argsResult);

    BOOST_TEST(result);
    BOOST_TEST(argParser.renamings.size() == 1);
    BOOST_TEST(argParser.renamings.at("foo") == "bar");
}
