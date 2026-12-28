
#include "predictor.h"

class MyPredictor : public BranchPredictor {
 private:
  static constexpr unsigned HISTORY_WIDTH = 12;

  static constexpr unsigned BIMODAL_BITS = 13;
  static constexpr unsigned BIMODAL_ENTRIES = (1U << BIMODAL_BITS);

  static constexpr unsigned GSHARE_BITS = 13;
  static constexpr unsigned GSHARE_ENTRIES = (1U << GSHARE_BITS);

  static constexpr unsigned LOOP_INDEX_BITS = 9;
  static constexpr unsigned LOOP_ENTRIES = (1U << LOOP_INDEX_BITS);

  Register pathHistory_{HISTORY_WIDTH, 0, Unsigned, "pathHistory"};

  Table globalCounters_{GSHARE_ENTRIES, 2, 1, Unsigned, "globalCounters"};
  Table baseCounters_{BIMODAL_ENTRIES, 2, 1, Unsigned, "baseCounters"};

  Table globalChooser_{BIMODAL_ENTRIES, 2, 1, Unsigned, "globalChooser"};
  Table loopChooser_{LOOP_ENTRIES, 2, 1, Unsigned, "loopChooser"};

  Table loopValid_{LOOP_ENTRIES, 1, 0, Unsigned, "loopValid"};
  Table loopDirection_{LOOP_ENTRIES, 1, 0, Unsigned, "loopDirection"};
  Table loopConfidence_{LOOP_ENTRIES, 2, 0, Unsigned, "loopConfidence"};

  Table loopTripCount_{LOOP_ENTRIES, 8, 0, Unsigned, "loopTripCount"};
  Table loopPeriod_{LOOP_ENTRIES, 8, 0, Unsigned, "loopPeriod"};

  static uint64_t getBaseIndex(uint64_t pc) {
    return (pc >> 2) % BIMODAL_ENTRIES;
  }

  static uint64_t getGlobalIndex(uint64_t pc, uint64_t history) {
    return ((pc >> 2) ^ history) % GSHARE_ENTRIES;
  }

  static uint64_t getLoopIndex(uint64_t pc) {
    return ((pc >> 2) ^ (pc >> 7)) % LOOP_ENTRIES;
  }

  bool isLoopTrained(uint64_t index) const {
    if (loopValid_.get(index) == 0)
      return false;

    if (loopConfidence_.get(index) < 2)
      return false;

    return loopPeriod_.get(index) != 0;
  }

  bool getLoopPrediction(uint64_t index) const {
    const bool expectedDirection = loopDirection_.get(index) != 0;
    const uint64_t currentCount = loopTripCount_.get(index);
    const uint64_t expectedCount = loopPeriod_.get(index);

    if (currentCount >= expectedCount)
      return !expectedDirection;

    return expectedDirection;
  }

  void trainBaseCounter(uint64_t index, bool taken) {
    if (taken) {
      baseCounters_.inc(index);
    } else {
      baseCounters_.dec(index);
    }
  }

  void trainGlobalCounter(uint64_t index, bool taken) {
    if (taken) {
      globalCounters_.inc(index);
    } else {
      globalCounters_.dec(index);
    }
  }

  void trainLoopPredictor(uint64_t index, bool taken) {
    if (loopValid_.get(index) == 0) {
      if (taken) {
        loopDirection_.set(index, 1);
      } else {
        loopDirection_.set(index, 0);
      }

      loopTripCount_.set(index, 1);
      loopValid_.set(index, 1);
      return;
    }

    const bool expectedDirection = loopDirection_.get(index) == 1;

    if (taken == expectedDirection) {
      if (loopTripCount_.get(index) < 255) {
        loopTripCount_.inc(index);
      }
      return;
    }

    const int64_t measuredCount = loopTripCount_.get(index);

    if (measuredCount > 0) {
      const uint64_t confidence = loopConfidence_.get(index);

      if (confidence == 0) {
        loopPeriod_.set(index, measuredCount);
        loopConfidence_.set(index, 1);
      } else {
        if (loopPeriod_.get(index) == measuredCount) {
          loopConfidence_.inc(index);
        } else {
          loopConfidence_.dec(index);

          if (loopConfidence_.get(index) == 0) {
            loopPeriod_.set(index, measuredCount);
          }
        }
      }
    }

    loopTripCount_.set(index, 1);
  }

  void updateChooser(
      uint64_t index,
      bool firstPrediction,
      bool secondPrediction,
      bool actualOutcome,
      Table& chooserTable) {

    if (firstPrediction == secondPrediction)
      return;

    if (firstPrediction == actualOutcome) {
      chooserTable.dec(index);
    } else {
      chooserTable.inc(index);
    }
  }

 public:
  bool predict(uint64_t pc) override {
    const uint64_t historyValue = pathHistory_.get();

    const uint64_t baseIdx = getBaseIndex(pc);
    const uint64_t globalIdx = getGlobalIndex(pc, historyValue);
    const uint64_t loopIdx = getLoopIndex(pc);

    const bool basePrediction = baseCounters_.get(baseIdx) >= 2;
    const bool globalPrediction = globalCounters_.get(globalIdx) >= 2;

    bool combinedPrediction = basePrediction;

    if (globalChooser_.get(baseIdx) >= 2) {
      combinedPrediction = globalPrediction;
    }

    if (isLoopTrained(loopIdx)) {
      const bool loopPrediction = getLoopPrediction(loopIdx);

      if (loopChooser_.get(loopIdx) >= 2) {
        return loopPrediction;
      }
    }

    return combinedPrediction;
  }

  void update(uint64_t pc, bool taken) override {
    const uint64_t historyValue = pathHistory_.get();

    const uint64_t baseIdx = getBaseIndex(pc);
    const uint64_t globalIdx = getGlobalIndex(pc, historyValue);
    const uint64_t loopIdx = getLoopIndex(pc);

    const bool basePrediction = baseCounters_.get(baseIdx) >= 2;
    const bool globalPrediction = globalCounters_.get(globalIdx) >= 2;

    bool combinedPrediction = basePrediction;

    if (globalChooser_.get(baseIdx) >= 2) {
      combinedPrediction = globalPrediction;
    }

    const bool loopAvailable = isLoopTrained(loopIdx);

    bool loopPrediction = combinedPrediction;

    if (loopAvailable) {
      loopPrediction = getLoopPrediction(loopIdx);
    }

    updateChooser(
        baseIdx,
        basePrediction,
        globalPrediction,
        taken,
        globalChooser_);

    if (loopAvailable) {
      updateChooser(
          loopIdx,
          combinedPrediction,
          loopPrediction,
          taken,
          loopChooser_);
    }

    trainBaseCounter(baseIdx, taken);
    trainGlobalCounter(globalIdx, taken);
    trainLoopPredictor(loopIdx, taken);

    pathHistory_.shiftIn(taken);
  }
};

REGISTER_PREDICTOR("mine", MyPredictor);
