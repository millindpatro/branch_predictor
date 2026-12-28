
#include "predictor.h"

class OneBitPredictor : public BranchPredictor {
 private:
  static constexpr unsigned HISTORY_BITS = 16;
  static constexpr unsigned NUM_ENTRIES = (1U << HISTORY_BITS);

  Table predictionTable_{NUM_ENTRIES, 1, 0, Unsigned, "predictionTable"};

  uint64_t getTableIndex(uint64_t address) const {
    return address % NUM_ENTRIES;
  }

 public:
  void update(uint64_t pc, bool taken) override {
    const uint64_t index = getTableIndex(pc);

    if (taken) {
      predictionTable_.set(index, 1);
    } else {
      predictionTable_.set(index, 0);
    }
  }

  bool predict(uint64_t pc) override {
    const uint64_t index = getTableIndex(pc);
    return predictionTable_.get(index) != 0;
  }
};

REGISTER_PREDICTOR("onebit", OneBitPredictor);
