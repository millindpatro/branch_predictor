
#include "predictor.h"

class TwoBitPredictor : public BranchPredictor {
 private:
  static constexpr unsigned INDEX_WIDTH = 15;
  static constexpr unsigned TABLE_LENGTH = (1U << INDEX_WIDTH);

  Table counterTable_{TABLE_LENGTH, 2, 1, Unsigned, "counterTable"};

  uint64_t getIndex(uint64_t address) {
    return address % TABLE_LENGTH;
  }

 public:
  void update(uint64_t pc, bool taken) override {
    const uint64_t position = getIndex(pc);
    const auto currentState = counterTable_.get(position);

    if (taken) {
      if (currentState < 3) {
        counterTable_.inc(position);
      }
    } else {
      if (currentState > 0) {
        counterTable_.dec(position);
      }
    }
  }

  bool predict(uint64_t pc) override {
    const uint64_t position = getIndex(pc);

    if (counterTable_.get(position) >= 2) {
      return true;
    }

    return false;
  }
};

REGISTER_PREDICTOR("twobit", TwoBitPredictor);
