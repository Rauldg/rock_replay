#include "ArgParser.hpp"
#include "ReplayGui.h"

#include <csignal>
#include <cstdlib>
#include <iomanip>
#include <iostream>

ReplayHandler replayHandler;

// Applies --start/--end/--start-index/--end-index. Prints the resolved window, which the SLAM evaluation records.
bool applyWindow(const ArgParser& argParser)
{
    const bool hasWindow = argParser.startTime || argParser.endTime || argParser.startIndex || argParser.endIndex;
    if(!hasWindow)
    {
        return true;
    }
    const uint64_t maxIndex = replayHandler.getMaxIndex();
    const base::Time logStart = replayHandler.getTimeAtIndex(0);
    uint64_t first = 0, last = maxIndex;
    if(argParser.startIndex)
    {
        first = *argParser.startIndex;
    }
    else if(argParser.startTime)
    {
        const base::Time start = logStart + base::Time::fromSeconds(*argParser.startTime);
        if(start > replayHandler.getTimeAtIndex(maxIndex))
        {
            std::cerr << "the replay should start at " << *argParser.startTime << " s, but the log ends at "
                      << (replayHandler.getTimeAtIndex(maxIndex) - logStart).toSeconds() << " s" << std::endl;
            return false;
        }
        first = replayHandler.indexAtTime(start);
    }
    if(argParser.endIndex)
    {
        last = *argParser.endIndex;
    }
    else if(argParser.endTime)
    {
        last = replayHandler.lastIndexAtOrBefore(logStart + base::Time::fromSeconds(*argParser.endTime));
    }
    if(first > maxIndex || !replayHandler.setSpan(first, last))
    {
        std::cerr << "the replay window [" << first << ", " << last << "] holds no sample, the log has the indices [0, "
                  << maxIndex << "]" << std::endl;
        return false;
    }
    const base::Time from = replayHandler.getTimeAtIndex(replayHandler.getMinSpan());
    const base::Time to = replayHandler.getTimeAtIndex(replayHandler.getMaxSpan());
    std::cout << std::fixed << std::setprecision(6) << "replay window: index " << replayHandler.getMinSpan() << ".."
              << replayHandler.getMaxSpan() << " of " << maxIndex << ", time " << from.toSeconds() << ".."
              << to.toSeconds() << " (log start " << logStart.toSeconds() << ", " << (from - logStart).toSeconds() << ".."
              << (to - logStart).toSeconds() << " s)" << std::endl;
    return true;
}

void startHeadless(const ArgParser& argParser)
{
    static bool no_exit = argParser.no_exit;
    std::signal(SIGINT, [](int sig) { replayHandler.stop(); no_exit = false; });
    replayHandler.init(argParser.fileNames, argParser.prefix, argParser.whiteListTokens, argParser.renamings);
    replayHandler.setReplaySpeed(argParser.speed);
    if(!applyWindow(argParser))
    {
        replayHandler.deinit();
        std::exit(1);
    }
    std::cout << "replay speed factor " << replayHandler.getReplayFactor() << std::endl;
    replayHandler.play();

    while(replayHandler.isPlaying())
    {
        if(!argParser.quiet){
            std::cout << "replaying [" << replayHandler.getCurIndex() << "/" << replayHandler.getMaxSpan()
                      << "]: " << replayHandler.getCurSamplePortName() << "\r";
        }
        usleep(5000);
    }

    std::cout << std::endl;
    // The status line above is only sampled. This one is exact and tells a complete replay from an interrupted one:
    // stopping resets the index, so it is smaller than the maximum then. The validation toolset reads this line.
    // The maximum is the end of the replay window, which is the last index of the log if no window is set.
    std::cout << "replay ended at index [" << replayHandler.getCurIndex() << "/" << replayHandler.getMaxSpan() << "]"
              << std::endl;

    replayHandler.stop();
    std::cout << "replay handler stopped" << std::endl;
    
    while(no_exit) sleep(1);
}

int startGui(int argc, char* argv[], const ArgParser& argParser)
{
    QApplication a(argc, argv);
    ReplayGui gui;

    gui.initReplayHandler(argParser.fileNames, argParser.prefix, argParser.whiteListTokens, argParser.renamings);
    gui.updateTaskView();

    gui.show();
    return a.exec();
}

int main(int argc, char* argv[])
{
    ArgParser argParser;
    if(argParser.parseArguments(argc, argv))
    {
        if(argParser.headless)
        {
            startHeadless(argParser);
        }
        else
        {
            startGui(argc, argv, argParser);
        }
    }

    return 0;
}
