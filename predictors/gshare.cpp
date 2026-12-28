
#include "predictor.h"

class GsharePredictor : public BranchPredictor {
 private:
  static constexpr unsigned TABLE_SIZE = 32763;
  static constexpr unsigned HISTORY_WIDTH = 10;

  Table patternTable_{TABLE_SIZE, 2, 1, Unsigned, "patternTable"};
  Register globalHistory_{HISTORY_WIDTH, 0, Unsigned, "globalHistory"};

  uint64_t calculateIndex(uint64_t address) {
    uint64_t shiftedAddress = address >> 2;
    uint64_t historyValue = globalHistory_.get();

    return (shiftedAddress ^ historyValue) % TABLE_SIZE;
  }

 public:
  void update(uint64_t pc, bool taken) override {
    const uint64_t tableIndex = calculateIndex(pc);

    if (taken) {
      patternTable_.inc(tableIndex);
    } else {
      patternTable_.dec(tableIndex);
    }

    globalHistory_.shiftIn(taken);
  }

  bool predict(uint64_t pc) override {
    const uint64_t tableIndex = calculateIndex(pc);
    return patternTable_.get(tableIndex) >= 2;
  }
};

REGISTER_PREDICTOR("gshare", GsharePredictor);
