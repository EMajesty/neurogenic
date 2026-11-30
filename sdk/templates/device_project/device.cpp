#include <neurogenic/sdk/device.hpp>
#include <algorithm>

namespace example {
class Gain final : public neurogenic::sdk::Processor {
  public:
    bool prepare(const neurogenic::sdk::PrepareSpecification &,
                 const neurogenic::sdk::InstanceState &state,
                 std::string &error) override {
        state_ = state; error.clear(); return true;
    }
    void activate() noexcept override {}
    void process(neurogenic::sdk::ProcessContext &context) noexcept override {
        for (std::size_t i = 0; i < context.output_left.size(); ++i) {
            context.output_left[i] = context.input_left[i];
            context.output_right[i] = context.input_right[i];
        }
    }
    void reset() noexcept override {}
    void deactivate() noexcept override {}
    bool capture_state(neurogenic::sdk::InstanceState &state,
                       std::string &error) const override {
        state = state_; error.clear(); return true;
    }
  private:
    neurogenic::sdk::InstanceState state_;
};
} // namespace example
