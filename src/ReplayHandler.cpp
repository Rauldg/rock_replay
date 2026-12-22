#include "ReplayHandler.hpp"

#include "LogFileHelper.hpp"

#include <algorithm>
#include <boost/algorithm/clamp.hpp>

// If the replay is later than this, the lost time is not caught up. Otherwise samples would be sent in a burst.
static constexpr int64_t MAX_LAG_US = 50000;

ReplayHandler::~ReplayHandler()
{
    deinit();
}

void ReplayHandler::init(
    const std::vector<std::string>& fileNames, const std::string& prefix, const std::vector<std::string>& whiteList,
    const std::map<std::string, std::string>& renamings)
{
    manager.init(fileNames, prefix, whiteList, renamings);
    gotSamplesToPlay = manager.getNumSamples();
    targetSpeed = 1.;
    currentSpeed = 0;
    curIndex = 0;
    finished = false;
    playing = false;
    running = true;
    replayWasValid = true;
    maxIdx = gotSamplesToPlay ? manager.getNumSamples() - 1 : 0;
    minSpan = 0;
    maxSpan = maxIdx;
    setSampleIndex(curIndex);

    if(gotSamplesToPlay)
    {
        replayThread = std::thread(std::bind(&ReplayHandler::replaySamples, this));
    }
}

void ReplayHandler::deinit()
{
    {
        std::lock_guard<std::mutex> lock(playMutex);
        playing = false;
        running = false;
    }
    playCondition.notify_one();

    if(gotSamplesToPlay && replayThread.joinable())
    {
        replayThread.join();
    }
}

std::map<std::string, std::vector<std::pair<std::string, std::string>>> ReplayHandler::getTaskNamesWithPorts()
{
    return manager.getTaskCollection();
}

void ReplayHandler::replaySamples()
{
    while(running)
    {
        setTimeStampBaselines();

        while(playing)
        {
            replayWasValid = manager.replaySample();
            if(curIndex < maxSpan)
            {
                calculateRelativeSpeed();
                next();
                calculateTimeToSleep();

                std::unique_lock<std::mutex> lock(playMutex);
                playCondition.wait_until(lock, nextSampleDue, [this] { return !playing || !running; });
            }
            else
            {
                finished = true;
                playing = false;
            }
        }
    }
}

void ReplayHandler::calculateTimeToSleep()
{
    // Add up due times instead of sleeping for each interval: neither rounding nor the time needed to send a sample
    // changes the replay speed.
    timeToSleep = (curMetadata.timeStamp - previousSampleTime).toMicroseconds() / targetSpeed;
    nextSampleDue += std::chrono::microseconds(timeToSleep);

    const auto now = std::chrono::steady_clock::now();
    if(now - nextSampleDue > std::chrono::microseconds(MAX_LAG_US))
    {
        nextSampleDue = now;
    }
    timeBeforeSleep = base::Time::now();
}

void ReplayHandler::calculateRelativeSpeed()
{
    int64_t diff = (base::Time::now() - timeBeforeSleep).toMicroseconds();
    if(diff && timeToSleep)
    {
        currentSpeed = static_cast<double>(timeToSleep) / diff;
    }
    else
    {
        currentSpeed = 1;
    }
}

void ReplayHandler::setTimeStampBaselines()
{
    timeBeforeSleep = base::Time::now();
    timeToSleep = 0;

    {
        std::unique_lock<std::mutex> lock(playMutex);
        playCondition.wait(lock, [this] { return playing || !running; });
    }
    nextSampleDue = std::chrono::steady_clock::now();
}

void ReplayHandler::stop()
{
    curIndex = minSpan;
    finished = false;

    std::lock_guard<std::mutex> lock(playMutex);
    playing = false;
    currentSpeed = 0;
    setSampleIndex(curIndex);
    playCondition.notify_one();
}

void ReplayHandler::setReplaySpeed(float speed)
{
    constexpr float minimumSpeed = 0.01;
    targetSpeed = std::max(speed, minimumSpeed);
}

void ReplayHandler::next()
{
    if(curIndex < maxSpan)
    {
        previousSampleTime = curMetadata.timeStamp;
        setSampleIndex(++curIndex);
    }
}

void ReplayHandler::previous()
{
    if(curIndex)
    {
        setSampleIndex(--curIndex);
    }
}

void ReplayHandler::setSampleIndex(uint64_t index)
{
    if(gotSamplesToPlay)
    {
        curIndex = boost::algorithm::clamp(index, minSpan, maxSpan);
        curMetadata = manager.setIndex(curIndex);
    }
    else
    {
        curMetadata.portName = "Not available";
        curMetadata.valid = true;
    }
}

bool ReplayHandler::setSpan(uint64_t minIdx, uint64_t maxIdx)
{
    maxIdx = std::min<uint64_t>(maxIdx, this->maxIdx);
    if(!gotSamplesToPlay || minIdx > maxIdx)
    {
        return false;
    }
    minSpan = minIdx;
    maxSpan = maxIdx;
    finished = false;
    setSampleIndex(minSpan);
    return true;
}

base::Time ReplayHandler::getTimeAtIndex(uint64_t index)
{
    if(!gotSamplesToPlay)
    {
        return base::Time();
    }
    const base::Time time = manager.setIndex(std::min<uint64_t>(index, maxIdx)).timeStamp;
    // setIndex also selects the sample to replay next, so go back to the current one
    curMetadata = manager.setIndex(curIndex);
    return time;
}

uint64_t ReplayHandler::indexAtTime(const base::Time& time)
{
    // The multi-file index is ordered by log time, so the first sample at or after `time` is found by bisection
    uint64_t low = 0, high = maxIdx;
    while(low < high)
    {
        const uint64_t mid = low + (high - low) / 2;
        if(manager.setIndex(mid).timeStamp < time)
        {
            low = mid + 1;
        }
        else
        {
            high = mid;
        }
    }
    curMetadata = manager.setIndex(curIndex);
    return low;
}

uint64_t ReplayHandler::lastIndexAtOrBefore(const base::Time& time)
{
    const uint64_t first = indexAtTime(time);
    if(getTimeAtIndex(first) <= time)
    {
        return first;
    }
    return first ? first - 1 : 0;
}

void ReplayHandler::setMinSpan(uint64_t minIdx)
{
    minSpan = minIdx;
}

void ReplayHandler::setMaxSpan(uint64_t maxIdx)
{
    maxSpan = maxIdx;
}

void ReplayHandler::play()
{
    {
        std::lock_guard<std::mutex> lock(playMutex);
        playing = true;
    }
    playCondition.notify_one();
}

void ReplayHandler::pause()
{
    {
        std::lock_guard<std::mutex> lock(playMutex);
        playing = false;
    }
    currentSpeed = 0;
}

// GCOVR_EXCL_START
void ReplayHandler::activateReplayForPort(const std::string& taskName, const std::string& portName, bool on)
{
    manager.activateReplayForPort(taskName, portName, on);
}
// GCOVR_EXCL_STOP
