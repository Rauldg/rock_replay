#include "ReplayHandler.hpp"

#include "LogFileHelper.hpp"
#include "FileLocationHandler.hpp"

#include <boost/test/unit_test.hpp>

ReplayHandler replayHandler;
const std::string logFolder = getLogFilePath();
const auto fileNames = LogFileHelper::parseFileNames({logFolder + "trajectory_follower_Logger.0.log"});

BOOST_AUTO_TEST_CASE(TestEmptyInit)
{
    replayHandler.init({}, "");

    BOOST_TEST(replayHandler.getCurIndex() == 0);
    BOOST_TEST(replayHandler.getMaxIndex() == 0);
    BOOST_TEST(replayHandler.getMinSpan() == 0);
    BOOST_TEST(replayHandler.getMaxSpan() == 0);

    replayHandler.deinit();
}

BOOST_AUTO_TEST_CASE(TestInit)
{
    replayHandler.init(fileNames, "");

    BOOST_TEST(replayHandler.getMaxIndex() == 848);
    BOOST_TEST(replayHandler.getCurIndex() == 0);
    BOOST_TEST(replayHandler.getCurrentSpeed() == 0);
    BOOST_TEST(replayHandler.getReplayFactor() == 1.);
    BOOST_TEST(replayHandler.getCurSamplePortName() == "trajectory_follower.follower_data");
    BOOST_TEST(!replayHandler.isPlaying());
    BOOST_TEST(!replayHandler.hasFinished());
    BOOST_TEST(replayHandler.getCurTimeStamp().find("08:20:786284") != std::string::npos);
    BOOST_TEST(replayHandler.canSampleBeReplayed());
}

BOOST_AUTO_TEST_CASE(TestSetSpeed)
{
    replayHandler.setReplaySpeed(0);
    BOOST_TEST(replayHandler.getReplayFactor() == 0.01f);

    replayHandler.setReplaySpeed(0.5);
    BOOST_TEST(replayHandler.getReplayFactor() == 0.5);
}

BOOST_AUTO_TEST_CASE(TestMinSpan)
{
    replayHandler.setMinSpan(10);
    replayHandler.setSampleIndex(9);

    BOOST_TEST(replayHandler.getMinSpan() == 10);
    BOOST_TEST(replayHandler.getCurIndex(), 9);
}

BOOST_AUTO_TEST_CASE(TestMaxSpan)
{
    replayHandler.setMaxSpan(100);
    replayHandler.setSampleIndex(101);

    BOOST_TEST(replayHandler.getMaxSpan() == 100);
    BOOST_TEST(replayHandler.getCurIndex(), 100);
}

BOOST_AUTO_TEST_CASE(TestNext)
{
    replayHandler.setMaxSpan(848);
    replayHandler.setSampleIndex(50);

    replayHandler.next();
    BOOST_TEST(replayHandler.getCurIndex() == 51);

    for(size_t i = 0; i < 800; i++)
    {
        replayHandler.next();
        BOOST_TEST(replayHandler.getCurIndex() <= 848);
    }
}

BOOST_AUTO_TEST_CASE(TestPrevious)
{
    replayHandler.setMinSpan(0);
    replayHandler.setSampleIndex(50);

    replayHandler.previous();
    BOOST_TEST(replayHandler.getCurIndex() == 49);

    for(size_t i = 0; i < 50; i++)
    {
        replayHandler.previous();
        BOOST_TEST(replayHandler.getCurIndex() >= 0);
    }
}

BOOST_AUTO_TEST_CASE(TestTaskCollection)
{
    auto tasksWithPortNames = replayHandler.getTaskNamesWithPorts();
    BOOST_TEST(tasksWithPortNames.size() == 1);
    BOOST_TEST(tasksWithPortNames.at("trajectory_follower").size() == 3);
}

BOOST_AUTO_TEST_CASE(TestPlay)
{
    replayHandler.setSampleIndex(0);
    replayHandler.play();

    std::this_thread::sleep_for(std::chrono::seconds(5));

    BOOST_TEST(replayHandler.isPlaying());
    BOOST_TEST(replayHandler.getCurrentSpeed() > 0);
    BOOST_TEST(replayHandler.canSampleBeReplayed());

    auto intermediateIndex = replayHandler.getCurIndex();
    replayHandler.stop();

    BOOST_TEST(!replayHandler.isPlaying());
    BOOST_TEST(!replayHandler.hasFinished());
    BOOST_TEST(replayHandler.getCurIndex() != intermediateIndex);
}

BOOST_AUTO_TEST_CASE(TestPause)
{
    replayHandler.setSampleIndex(0);
    replayHandler.play();

    std::this_thread::sleep_for(std::chrono::seconds(5));
    replayHandler.pause();

    auto intermediateIndex = replayHandler.getCurIndex();
    std::this_thread::sleep_for(std::chrono::seconds(1));

    BOOST_TEST(replayHandler.getCurIndex() == intermediateIndex);
    BOOST_TEST(intermediateIndex > 0);
    BOOST_TEST(!replayHandler.isPlaying());
    BOOST_TEST(!replayHandler.hasFinished());
}

BOOST_AUTO_TEST_CASE(TestPlayThrough)
{
    replayHandler.setSampleIndex(0);
    replayHandler.setReplaySpeed(10.);
    replayHandler.play();

    std::this_thread::sleep_for(std::chrono::seconds(10));

    BOOST_TEST(replayHandler.getCurIndex() == replayHandler.getMaxIndex());
    BOOST_TEST(replayHandler.hasFinished());
    BOOST_TEST(!replayHandler.isPlaying());
}

BOOST_AUTO_TEST_CASE(TestTimeLookup)
{
    replayHandler.setMinSpan(0);
    replayHandler.setMaxSpan(replayHandler.getMaxIndex());
    replayHandler.setSampleIndex(0);

    const base::Time first = replayHandler.getTimeAtIndex(0);
    const base::Time last = replayHandler.getTimeAtIndex(replayHandler.getMaxIndex());
    BOOST_TEST(first < last);
    // Looking up a time does not move the current sample
    BOOST_TEST(replayHandler.getCurIndex() == 0);

    BOOST_TEST(replayHandler.indexAtTime(first - base::Time::fromSeconds(1)) == 0);
    BOOST_TEST(replayHandler.indexAtTime(first) == 0);
    BOOST_TEST(replayHandler.indexAtTime(last + base::Time::fromSeconds(1)) == replayHandler.getMaxIndex());
    BOOST_TEST(replayHandler.lastIndexAtOrBefore(first - base::Time::fromSeconds(1)) == 0);
    BOOST_TEST(replayHandler.lastIndexAtOrBefore(last + base::Time::fromSeconds(1)) == replayHandler.getMaxIndex());

    // Every sample found for a time is the first one at or after it, and the one before is earlier
    const base::Time middle = first + (last - first) * 0.5;
    const uint64_t index = replayHandler.indexAtTime(middle);
    BOOST_TEST(replayHandler.getTimeAtIndex(index) >= middle);
    BOOST_TEST(replayHandler.getTimeAtIndex(index - 1) < middle);
    const uint64_t before = replayHandler.lastIndexAtOrBefore(middle);
    BOOST_TEST(replayHandler.getTimeAtIndex(before) <= middle);
    BOOST_TEST(replayHandler.getTimeAtIndex(before + 1) > middle);
}

BOOST_AUTO_TEST_CASE(TestSetSpan)
{
    BOOST_TEST(!replayHandler.setSpan(100, 99));
    BOOST_TEST(replayHandler.setSpan(100, 100000));
    BOOST_TEST(replayHandler.getMinSpan() == 100);
    BOOST_TEST(replayHandler.getMaxSpan() == replayHandler.getMaxIndex());
    BOOST_TEST(replayHandler.getCurIndex() == 100);
}

BOOST_AUTO_TEST_CASE(TestPlayWindow)
{
    BOOST_TEST(replayHandler.setSpan(200, 300));
    replayHandler.setReplaySpeed(100.);
    replayHandler.play();

    for(int i = 0; i < 200 && !replayHandler.hasFinished(); i++)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    BOOST_TEST(replayHandler.hasFinished());
    BOOST_TEST(replayHandler.getCurIndex() == 300);
    replayHandler.stop();
    BOOST_TEST(replayHandler.getCurIndex() == 200);
    BOOST_TEST(replayHandler.setSpan(0, replayHandler.getMaxIndex()));
}

BOOST_AUTO_TEST_CASE(TestDeinit)
{
    replayHandler.deinit();
    BOOST_TEST(!replayHandler.isPlaying());
}
