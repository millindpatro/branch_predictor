
#include "predictor.h"

class TournamentPredictor : public BranchPredictor {
 private:
  static constexpr unsigned HISTORY_WIDTH = 10;
  static constexpr unsigned PC_INDEX_WIDTH = 10;

  static constexpr unsigned PC_TABLE_SIZE = (1U << PC_INDEX_WIDTH);
  static constexpr unsigned HISTORY_TABLE_SIZE = (1U << HISTORY_WIDTH);

  Register globalHistory_{HISTORY_WIDTH, 0, Unsigned, "globalHistory"};

  Table chooserTable_{PC_TABLE_SIZE, 2, 1, Unsigned, "chooserTable"};
  Table globalTable_{HISTORY_TABLE_SIZE, 2, 1, Unsigned, "globalTable"};
  Table localTable_{HISTORY_TABLE_SIZE, 2, 1, Unsigned, "localTable"};

  Table localHistory_{PC_TABLE_SIZE, HISTORY_WIDTH, 0, Unsigned, "localHistory"};

  uint64_t getLocalIndex(uint64_t address) {
    return address % PC_TABLE_SIZE;
  }

  uint64_t getGlobalIndex(uint64_t address) {
    uint64_t pcValue = address >> 2;
    uint64_t historyValue = globalHistory_.get();

    return (pcValue ^ historyValue) % HISTORY_TABLE_SIZE;
  }

 public:
  void update(uint64_t pc, bool taken) override {
    const uint64_t localIdx = getLocalIndex(pc);
    const uint64_t historyValue = localHistory_.get(localIdx);
    const uint64_t globalIdx = getGlobalIndex(pc);

    const bool localResult = localTable_.get(historyValue) >= 2;
    const bool globalResult = globalTable_.get(globalIdx) >= 2;

    if (localResult != globalResult) {
      if (localResult == taken) {
        chooserTable_.dec(localIdx);
      } else if (globalResult == taken) {
        chooserTable_.inc(localIdx);
      }
    }

    if (taken) {
      localTable_.inc(historyValue);
      globalTable_.inc(globalIdx);
    } else {
      localTable_.dec(historyValue);
      globalTable_.dec(globalIdx);
    }

    uint64_t updatedHistory = historyValue << 1;

    if (taken) {
      updatedHistory |= 1U;
    }

    updatedHistory &= (HISTORY_TABLE_SIZE - 1);
    localHistory_.set(localIdx, updatedHistory);

    globalHistory_.shiftIn(taken);
  }

  bool predict(uint64_t pc) override {
    const uint64_t localIdx = getLocalIndex(pc);
    const uint64_t historyValue = localHistory_.get(localIdx);
    const uint64_t globalIdx = getGlobalIndex(pc);

    const bool localResult = localTable_.get(historyValue) >= 2;
    const bool globalResult = globalTable_.get(globalIdx) >= 2;

    if (chooserTable_.get(localIdx) >= 2) {
      return globalResult;
    }

    return localResult;
  }
};

REGISTER_PREDICTOR("tournament", TournamentPredictor);
