#include "granular_reference.hpp"
#include "neurogenic/audio/sample.hpp"
#include "neurogenic/audio/engine.hpp"
#include "neurogenic/device/assets.hpp"
#include "neurogenic/device/lifecycle.hpp"
#include "neurogenic/dsp/granular.hpp"
#include "neurogenic/dsp/granular_history.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
void require(bool value, const char *message) {
    if (!value) throw std::runtime_error(message);
}

neurogenic::granular::SourceView source_view(const std::vector<float> &data,
                                             std::uint32_t rate = 1000,
                                             std::uint16_t channels = 1) {
    return {{1}, 7, data.data(), data.size() / channels, channels, rate,
            0, data.size() / channels};
}

std::vector<float> render_partition(std::span<const std::size_t> blocks,
                                    std::uint64_t seed) {
    std::vector<float> source(257);
    for (std::size_t i = 0; i < source.size(); ++i)
        source[i] = std::sin(static_cast<float>(i) * 0.071F);
    neurogenic::granular::Kernel kernel(1000, seed);
    kernel.set_source(source_view(source));
    neurogenic::granular::Parameters parameters;
    parameters.duration_ms = 31; parameters.density = 73;
    parameters.density_variation = 0.7F; parameters.position = 0.5F;
    parameters.position_spray = 0.4F; parameters.pitch_variation = 3;
    parameters.reverse_probability = 0.35F; parameters.stereo_spread = 1;
    parameters.interpolation = neurogenic::granular::Interpolation::cubic;
    parameters.boundary = neurogenic::granular::Boundary::wrap;
    kernel.set_parameters(parameters); require(kernel.note_on(0), "note on");
    std::vector<float> output;
    for (auto count : blocks) {
        const auto offset = output.size(); output.resize(offset + count);
        std::vector<float> right(count);
        kernel.process({output.data() + offset, count}, right);
    }
    return output;
}
} // namespace

int main() {
    using namespace neurogenic;
    using namespace neurogenic::granular;
    try {
        StereoHistory history;
        require(history.prepare(10, 1.0F), "prepared bounded stereo history");
        for (int frame = 0; frame < 12; ++frame)
            history.write(static_cast<float>(frame), -static_cast<float>(frame));
        const auto history_source = history.source(1.0F, 0);
        require(history_source.valid() && history_source.frames == 10 &&
                    history_source.sample(0, 0) == 2.0F &&
                    history_source.sample(9, 1) == -11.0F,
                "history ring wrap preserves absolute stereo addressing");
        for (int frame = 12; frame < 22; ++frame)
            history.write(static_cast<float>(frame), -static_cast<float>(frame));
        require(history_source.sample(0, 0) == 0.0F,
                "expired history snapshot cannot read overwritten audio");
        const auto pre_clear_generation = history.capture_generation();
        const auto pre_clear_position = history.write_position();
        const auto pre_clear_source = history.source(1.0F, 0);
        history.clear();
        require(history.capture_generation() != pre_clear_generation &&
                    history.write_position() == pre_clear_position,
                "history clear advances generation without reusing addresses");
        for (int frame = 0; frame < 10; ++frame) history.write(99.0F, -99.0F);
        require(pre_clear_source.sample(0, 0) == 0.0F,
                "previous capture generation cannot read new recording");

        RollingCapture capture;
        require(capture.prepare(10, 1.0F, 1.0F),
                "prepare bounded rolling capture");
        std::array<float, 20> capture_left{}, capture_right{};
        for (std::size_t frame = 0; frame < capture_left.size(); ++frame) {
            capture_left[frame] = static_cast<float>(frame);
            capture_right[frame] = -static_cast<float>(frame);
        }
        capture.process(capture_left, capture_right);
        std::string capture_error;
        require(capture.request_retain(0, 6, 101, capture_error),
                "request retained region A");
        require(capture.snapshot().retention_pending[0],
                "retained region reports pending materialization");
        capture.process({}, {}, 3);
        require(!capture.retained(0), "partial retention is not published");
        capture.process({}, {}, 3);
        auto retained_a = capture.retained(0);
        require(retained_a && retained_a->sample &&
                    retained_a->sample->frames() == 6 &&
                    retained_a->sample->interleaved[0] == 14.0F &&
                    retained_a->sample->interleaved[11] == -19.0F,
                "retained region materializes exact stereo history incrementally");
        for (std::size_t frame = 0; frame < capture_left.size(); ++frame) {
            capture_left[frame] = 100.0F + static_cast<float>(frame);
            capture_right[frame] = -capture_left[frame];
        }
        capture.process(capture_left, capture_right);
        require(retained_a->sample->interleaved[0] == 14.0F,
                "retained immutable region survives rolling-history overwrite");
        require(capture.request_retain(1, 4, 202, capture_error),
                "request independent retained region B");
        capture.process({}, {});
        auto retained_b = capture.retained(1);
        require(retained_b && retained_b->sample->interleaved[0] == 116.0F &&
                    capture.snapshot().retained[0] == 101 &&
                    capture.snapshot().retained[1] == 202,
                "independent retained regions publish stable identities");
        require(capture.request_retain(0, 3, 303, capture_error) &&
                    capture.cancel(0) && capture.snapshot().retention_pending[0],
                "cancellation retains ownership until callback acknowledgement");
        capture.begin_callback(1);
        require(!capture.snapshot().retention_pending[0] &&
                    capture.snapshot().canceled_requests == 1,
                "callback acknowledges retained region cancellation");
        const auto capture_generation = capture.snapshot().capture_generation;
        capture.reset();
        capture.begin_callback();
        require(capture.snapshot().capture_generation != capture_generation &&
                    capture.snapshot().valid_begin == capture.snapshot().valid_end,
                "rolling reset invalidates capture generation and valid range");

        // The reusable recorder is fed by the ordinary post-master engine tap,
        // not a test-only DSP path.
        AudioEngine capture_engine{48000};
        RollingCapture engine_capture;
        require(engine_capture.prepare(48000, 1.0F, 1.0F),
                "prepare engine rolling capture");
        require(engine_capture.memory_bytes() == 1'920'000,
                "rolling capture memory budget is explicit and bounded");
        engine_capture.select_source(RollingCaptureSource::master_post_effects);
        capture_engine.set_rolling_capture(&engine_capture);
        Sample engine_sample{48000, 2, std::vector<float>(2048, 0.25F)};
        capture_engine.set_sample(std::move(engine_sample));
        capture_engine.trigger(60, 1.0F);
        std::array<float, 256> engine_left{}, engine_right{};
        capture_engine.process(engine_left, engine_right);
        require(engine_capture.snapshot().valid_end == 256 &&
                    engine_capture.request_retain(0, 128, 404, capture_error),
                "ordinary engine master tap feeds rolling capture");
        capture_engine.process(engine_left, engine_right);
        auto engine_region = engine_capture.retained(0);
        require(engine_region && std::any_of(
                    engine_region->sample->interleaved.begin(),
                    engine_region->sample->interleaved.end(),
                    [](float value) { return std::abs(value) > 1e-6F; }),
                "production-routed retained region contains audible PCM");
        capture_engine.set_rolling_capture(nullptr);

        require(std::abs(Kernel::evaluate_window(Window::hann, 0, 101)) < 1e-6F,
                "hann begins at zero");
        require(std::abs(Kernel::evaluate_window(Window::hann, 100, 101)) < 1e-6F,
                "hann ends at zero");
        require(std::abs(Kernel::evaluate_window(Window::hann, 25, 101) -
                         Kernel::evaluate_window(Window::hann, 75, 101)) < 1e-6F,
                "hann symmetry");
        require(Kernel::evaluate_window(Window::rectangular, 0, 10) == 1.0F,
                "rectangular endpoint");
        require(Kernel::evaluate_window(Window::triangle, 50, 101) == 1.0F,
                "triangle peak");
        require(Kernel::evaluate_window(Window::tukey, 50, 101, 0.5F) == 1.0F,
                "tukey plateau");
        Kernel missing(48000, 1);
        require(!missing.trigger(0) && missing.diagnostics().rejected == 1,
                "missing source rejects trigger");

        const std::vector<float> curve{0.0F, 1.0F, 4.0F, 9.0F};
        const auto interpolate = [&](Interpolation interpolation) {
            Kernel kernel(1000, 7); kernel.set_source(source_view(curve));
            Parameters p; p.density = 0; p.position = 0.5F; p.duration_ms = 5;
            p.amplitude = 1; p.output_gain = 1; p.window = Window::rectangular;
            p.boundary = Boundary::clamp; p.interpolation = interpolation;
            kernel.set_parameters(p); require(kernel.trigger(0), "interpolation trigger");
            std::array<float, 1> l{}, r{}; kernel.process(l, r); return l[0];
        };
        const auto pan_gain = 1.0F;
        require(std::abs(interpolate(Interpolation::linear) - 2.5F * pan_gain) < 1e-5F,
                "linear fractional interpolation");
        require(std::abs(interpolate(Interpolation::cubic) - 2.25F * pan_gain) < 1e-5F,
                "cubic fractional interpolation");

        Kernel reverse(1000, 8); reverse.set_source(source_view(curve));
        Parameters reverse_parameters; reverse_parameters.density = 0;
        reverse_parameters.position = 1; reverse_parameters.duration_ms = 5;
        reverse_parameters.amplitude = 1; reverse_parameters.window = Window::rectangular;
        reverse_parameters.boundary = Boundary::clamp;
        reverse_parameters.reverse_probability = 1;
        reverse.set_parameters(reverse_parameters); require(reverse.trigger(0), "reverse trigger");
        std::array<float, 3> reverse_left{}, reverse_right{};
        reverse.process(reverse_left, reverse_right);
        require(reverse_left[0] > reverse_left[1] && reverse_left[1] > reverse_left[2],
                "reverse signed playback");

        std::array<float, 16> old_source{}; old_source.fill(1.0F);
        std::array<float, 16> replacement_source{};
        Kernel retained(1000, 9);
        retained.set_source({{3}, 1, old_source.data(), old_source.size(), 1,
                             1000, 0, old_source.size()});
        reverse_parameters.reverse_probability = 0; reverse_parameters.position = 0;
        reverse_parameters.boundary = Boundary::wrap;
        retained.set_parameters(reverse_parameters); require(retained.trigger(0), "old source trigger");
        retained.set_source({{3}, 2, replacement_source.data(), replacement_source.size(), 1,
                             1000, 0, replacement_source.size()});
        std::array<float, 2> retained_left{}, retained_right{};
        retained.process(retained_left, retained_right);
        require(retained_left[0] > 0, "active grain retains immutable source version");

        const std::array<float, 8> stereo_source{1, 0, 1, 0, 1, 0, 1, 0};
        Kernel stereo(1000, 10);
        stereo.set_source({{4}, 1, stereo_source.data(), 4, 2, 1000, 0, 4});
        stereo.set_parameters(reverse_parameters); require(stereo.trigger(0), "stereo trigger");
        std::array<float, 1> stereo_left{}, stereo_right{};
        stereo.process(stereo_left, stereo_right);
        require(stereo_left[0] > 0 && stereo_right[0] == 0,
                "stereo source channels preserved");

        std::vector<float> constant(2000, 1.0F);
        Kernel schedule(1000, 42); schedule.set_source(source_view(constant));
        Parameters periodic; periodic.density = 100; periodic.duration_ms = 5;
        periodic.window = Window::rectangular; periodic.boundary = Boundary::wrap;
        schedule.set_parameters(periodic); require(schedule.note_on(0), "periodic note");
        std::array<float, 101> left{}, right{};
        schedule.process(left, right);
        require(schedule.diagnostics().started == 11, "exact periodic starts");

        const std::array<std::size_t, 1> one{4096};
        const std::array<std::size_t, 7> divided{31, 257, 3, 1024, 511, 2000, 270};
        const auto contiguous = render_partition(one, 99);
        const auto partitioned = render_partition(divided, 99);
        require(contiguous == partitioned, "callback partition independent output");
        require(render_partition(one, 100) != contiguous, "seed changes output");
        const auto seeded = render_partition(one, 321);
        require(seeded == render_partition(one, 321),
                "authored seed is not reproducible");

        std::array<float, 1> single_source{0.75F};
        Kernel boundaries(48000, 1);
        boundaries.set_source({{2}, 1, single_source.data(), 1, 1, 48000, 0, 1});
        Parameters edge; edge.density = 0; edge.duration_ms = 5;
        edge.window = Window::rectangular; edge.boundary = Boundary::wrap;
        edge.pitch_semitones = 48; boundaries.set_parameters(edge);
        require(boundaries.trigger(0), "single-frame trigger");
        std::array<float, 64> edge_left{}, edge_right{};
        boundaries.process(edge_left, edge_right);
        require(std::all_of(edge_left.begin(), edge_left.end(), [](float value) {
            return std::isfinite(value);
        }), "single-frame boundary finite");

        Kernel pressure(48000, 2); pressure.set_source(source_view(constant, 48000));
        edge.duration_ms = 1000; pressure.set_parameters(edge);
        std::size_t accepted{};
        for (std::size_t i = 0; i < Kernel::maximum_grains + 10; ++i)
            accepted += pressure.trigger(0) ? 1 : 0;
        require(accepted == Kernel::maximum_grains, "bounded grain pool");
        require(pressure.diagnostics().rejected == 10, "pressure diagnostics");
        pressure.reset(); pressure.set_source(source_view(constant, 48000));
        pressure.set_parameters(edge); pressure.set_grain_limit(7);
        accepted = 0;
        for (std::size_t i = 0; i < 12; ++i)
            accepted += pressure.trigger(0) ? 1 : 0;
        require(accepted == 7 && pressure.diagnostics().rejected == 5,
                "configured grain admission limit");
        pressure.reset(); require(pressure.diagnostics().active_grains == 0, "panic reset");

        SharedAdmission shared{3};
        Kernel cloud_a(48000, 31), cloud_b(48000, 32);
        cloud_a.set_source(source_view(constant, 48000));
        cloud_b.set_source(source_view(constant, 48000));
        cloud_a.set_parameters(edge); cloud_b.set_parameters(edge);
        cloud_a.set_shared_admission(&shared, 0); cloud_b.set_shared_admission(&shared, 1);
        cloud_a.set_shared_requesting(true); cloud_b.set_shared_requesting(true);
        require(cloud_a.trigger(0) && cloud_a.trigger(0) &&
                    !cloud_a.trigger(0) && cloud_b.trigger(0),
                "shared contention reserves a deterministic share for both clouds");
        require(!cloud_b.trigger(0) && shared.active == 3 && shared.rejected == 2 &&
                    shared.active_by_owner[0] == 2 && shared.active_by_owner[1] == 1,
                "shared final-slot fairness and diagnostics");
        cloud_a.set_grain_limit(0); // disabling A retains its two active grains
        shared.limit = 1;           // reducing below active permits natural retirement only
        require(!cloud_b.trigger(0) && shared.active == 3,
                "over-budget retirement state blocks admission");
        cloud_a.reset();
        require(shared.active == 1 && !cloud_b.trigger(0),
                "disabled-cloud retirement remains shared-accounted");
        cloud_b.reset();
        require(shared.active == 0 && cloud_b.trigger(0),
                "admission recovers after natural retirement");

        Kernel generation_reference(48000, 77), generation_reuse(48000, 77);
        for (auto *kernel : {&generation_reference, &generation_reuse}) {
            kernel->set_source(source_view(constant, 48000));
            kernel->set_parameters(edge);
            require(kernel->note_on(0), "generation note on");
            kernel->set_voice_gain(0, 0.25F);
            require(kernel->trigger(0), "generation old grain");
        }
        require(generation_reuse.note_on(0), "reuse voice slot");
        generation_reuse.set_voice_gain(0, 1.0F);
        std::array<float, 32> generation_ref_left{}, generation_ref_right{};
        std::array<float, 32> generation_reuse_left{}, generation_reuse_right{};
        generation_reference.process(generation_ref_left, generation_ref_right);
        generation_reuse.process(generation_reuse_left, generation_reuse_right);
        require(generation_ref_left == generation_reuse_left,
                "surviving grain does not inherit reused-slot envelope");

        // Stereo source width and grain pan are independent. Neutral width
        // preserves an anti-phase stereo fixture; zero width produces its
        // intentional mono-compatible cancellation without pan changing it.
        std::array<float, 128> width_source{};
        for (std::size_t frame = 0; frame < width_source.size() / 2; ++frame) {
            width_source[frame * 2] = 1.0F;
            width_source[frame * 2 + 1] = -1.0F;
        }
        SourceView stereo_view{{44}, 1, width_source.data(), 64, 2, 48000, 0, 64};
        auto render_width = [&](float width, float pan) {
            Kernel spatial{48000, 12};
            spatial.set_source(stereo_view);
            Parameters spatial_parameters;
            spatial_parameters.duration_ms = 5.0F;
            spatial_parameters.density = 0.0F;
            spatial_parameters.amplitude = 1.0F;
            spatial_parameters.window = Window::rectangular;
            spatial_parameters.source_width = width;
            spatial_parameters.stereo_spread = pan;
            spatial.set_parameters(spatial_parameters);
            require(spatial.note_on(0) && spatial.trigger(0), "spatial grain");
            std::array<float, 8> left{}, right{};
            spatial.process(left, right);
            return std::pair{left, right};
        };
        const auto neutral = render_width(0.5F, 0.0F);
        require(neutral.first[1] > 0.9F && neutral.second[1] < -0.9F,
                "neutral width preserves stereo source channels");
        const auto mono = render_width(0.0F, 0.0F);
        require(std::abs(mono.first[1]) < 1e-6F &&
                    std::abs(mono.second[1]) < 1e-6F,
                "zero width is mono compatible");
        const auto varied_pan = render_width(0.5F, 1.0F);
        require(varied_pan.first[1] * varied_pan.second[1] < 0.0F,
                "pan variation retains stereo source polarity");

        DeviceRegistry registry; std::string error;
        require(register_neurogenic_granular_reference(registry, error), "register wrapper");
        const auto *descriptor = registry.resolve(neurogenic_granular_reference_type);
        require(descriptor && descriptor->parameters.size() == 10, "reference descriptor");
        auto sample = std::make_shared<Sample>(); sample->sample_rate = 48000;
        sample->channels = 1; sample->interleaved.resize(2048);
        for (std::size_t i = 0; i < sample->interleaved.size(); ++i)
            sample->interleaved[i] = std::sin(static_cast<float>(i) * 0.03F);
        PreparedSampleAsset prepared{{9}, 3, sample}; PreparedDeviceAssets assets;
        require(assets.prepare({&prepared, 1}, 48000, error), "prepare asset");
        DeviceInstanceState state; state.type = descriptor->type; state.instance = {88};
        state.audio_outputs = 2; state.assets = {{9}};
        for (const auto &parameter : descriptor->parameters)
            state.parameter_values.push_back({parameter.id, parameter.default_value});
        DevicePrepareSpecification specification; specification.prepared_assets = &assets;
        auto processor = descriptor->source_factory();
        require(processor->prepare(specification, state, error), "prepare wrapper");
        processor->activate();
        std::array<float, 512> wrapper_left{}, wrapper_right{}, input{};
        const DeviceEvent note{DeviceEventType::note_on, 17, 0, {88}, {1, 1, 1}, 1, 60};
        const std::array<DeviceEvent, 1> events{note};
        DeviceProcessContext context{input, input, wrapper_left, wrapper_right,
                                     events, {}, {88}, 48000};
        processor->process(context);
        require(std::any_of(wrapper_left.begin() + 17, wrapper_left.end(),
                            [](float value) { return std::abs(value) > 1e-7F; }),
                "wrapper audible after sample-offset note");
        DeviceInstanceState captured;
        require(processor->capture_state(captured, error) &&
                validate_device_state(captured, error), "wrapper state round trip");
        processor->reset(); processor->deactivate();

        DeviceGraphConfiguration graph_configuration;
        DeviceInstanceConfiguration instance;
        instance.state = state; instance.category = DeviceCategory::instrument;
        instance.track = {1}; graph_configuration.instances.push_back(instance);
        PreparedDeviceGraph graph;
        require(graph.prepare(graph_configuration, registry, specification, error),
                "prepare ordinary device graph");
        graph.activate(); wrapper_left.fill(0); wrapper_right.fill(0);
        graph.process(wrapper_left, wrapper_right, events, {}, nullptr);
        require(std::any_of(wrapper_left.begin() + 17, wrapper_left.end(),
                            [](float value) { return std::abs(value) > 1e-7F; }),
                "ordinary graph audible granular PCM");
        graph.reset(); graph.deactivate();

        DeviceRegistry production_registry;
        require(register_builtin_devices(production_registry, error),
                "register production granular instrument");
        const auto *production = production_registry.resolve("synth.granular.v1");
        require(production && production->source_factory &&
                    production->parameters.size() == 69 &&
                    production->asset_requirements.size() == 2,
                "dual-cloud production descriptor");
        const auto production_parameter = [&](std::string_view id) -> const DeviceParameterDescriptor * {
            const auto found = std::find_if(production->parameters.begin(),
                production->parameters.end(), [&](const auto &parameter) {
                    return parameter.id.value == id;
                });
            return found == production->parameters.end() ? nullptr : &*found;
        };
        require(production_parameter("decay") && production_parameter("sustain") &&
                    production_parameter("cloud-a-pitch-mode") &&
                    production_parameter("cloud-a-scale") &&
                    production_parameter("cloud-a-density-sync") &&
                    production_parameter("resonance") &&
                    production_parameter("resonance")->available,
                "production musical parameter inventory");
        auto second_sample = std::make_shared<Sample>(*sample);
        for (std::size_t i = 0; i < second_sample->interleaved.size(); ++i)
            second_sample->interleaved[i] = std::cos(static_cast<float>(i) * 0.021F);
        const std::array<PreparedSampleAsset, 2> production_samples{{
            {{9}, 3, sample}, {{10}, 4, second_sample}}};
        PreparedDeviceAssets production_assets;
        require(production_assets.prepare(production_samples, 48000, error),
                "prepare independent cloud assets");
        DeviceInstanceState production_state;
        production_state.type = production->type;
        production_state.instance = {104};
        production_state.implementation_version = production->implementation_version;
        production_state.state_format = production->state_format;
        production_state.audio_outputs = 2;
        production_state.assets = {{9}, {10}};
        for (const auto &parameter : production->parameters)
            production_state.parameter_values.push_back(
                {parameter.id, parameter.default_value});
        DevicePrepareSpecification production_spec;
        production_spec.prepared_assets = &production_assets;
        auto production_processor = production->source_factory();
        require(production_processor->prepare(production_spec, production_state, error),
                "prepare production granular instrument");
        production_processor->activate();
        std::array<float, 4096> production_left{}, production_right{}, silence{};
        const std::array<DeviceEvent, 3> production_events{{
            {DeviceEventType::note_on, 13, 0, {104}, {1, 7, 1}, 0.9F, 60},
            {DeviceEventType::note_on, 29, 0, {104}, {1, 7, 2}, 0.7F, 60},
            {DeviceEventType::note_off, 700, 0, {104}, {1, 7, 1}, 0.0F, 60}}};
        DeviceProcessContext production_context{silence, silence, production_left,
            production_right, production_events, {}, {104}, 48000};
        production_processor->process(production_context);
        require(std::any_of(production_left.begin() + 13, production_left.end(),
                            [](float value) { return std::abs(value) > 1e-7F; }),
                "production dual-cloud PCM through common processor");
        require(std::all_of(production_left.begin(), production_left.end(),
                            [](float value) { return std::isfinite(value); }),
                "production output finite");
        DeviceInstanceState production_captured;
        require(production_processor->capture_state(production_captured, error) &&
                    production_captured.assets == production_state.assets,
                "production state retains independent assets");

        // Audio traversal is runtime-only: it must not rewrite the authored
        // source-position value captured into project state.
        const auto position_index = std::find_if(production_state.parameter_values.begin(),
            production_state.parameter_values.end(), [](const auto &value) {
                return value.id.value == "cloud-a-position";
            });
        const auto scan_index = std::find_if(production_state.parameter_values.begin(),
            production_state.parameter_values.end(), [](const auto &value) {
                return value.id.value == "cloud-a-scan-speed";
            });
        require(position_index != production_state.parameter_values.end() &&
                    scan_index != production_state.parameter_values.end(),
                "production traversal descriptors");
        const auto position_runtime = static_cast<std::uint32_t>(
            position_index - production_state.parameter_values.begin());
        const auto scan_runtime = static_cast<std::uint32_t>(
            scan_index - production_state.parameter_values.begin());
        const std::array<DeviceEvent, 2> traversal_events{{
            {DeviceEventType::parameter, 0, position_runtime, {104}, {}, 0.25F},
            {DeviceEventType::parameter, 0, scan_runtime, {104}, {}, 2.0F}}};
        production_context.events = traversal_events;
        production_processor->process(production_context);
        require(production_processor->capture_state(production_captured, error),
                "capture after traversal");
        require(std::find_if(production_captured.parameter_values.begin(),
                    production_captured.parameter_values.end(), [](const auto &value) {
                        return value.id.value == "cloud-a-position" && value.value == 0.25F;
                    }) != production_captured.parameter_values.end(),
                "runtime traversal does not mutate authored position");

        // Asset slots are structural identities, not a compact list. An empty
        // Cloud A slot must not shift Cloud B's binding into Cloud A.
        auto cloud_b_state = production_state;
        cloud_b_state.instance = {105};
        cloud_b_state.assets = {{0}, {10}};
        for (auto &value : cloud_b_state.parameter_values) {
            if (value.id.value == "cloud-balance") value.value = 1.0F;
            if (value.id.value == "cloud-a-enabled") value.value = 0.0F;
        }
        auto cloud_b_processor = production->source_factory();
        require(cloud_b_processor->prepare(production_spec, cloud_b_state, error),
                "prepare Cloud-B-only stable asset slot");
        cloud_b_processor->activate();
        std::array<float, 1024> cloud_b_left{}, cloud_b_right{};
        const std::array<DeviceEvent, 1> cloud_b_events{{
            {DeviceEventType::note_on, 0, 0, {105}, {1, 8, 1}, 1.0F, 60}}};
        DeviceProcessContext cloud_b_context{silence, silence, cloud_b_left,
            cloud_b_right, cloud_b_events, {}, {105}, 48000};
        cloud_b_processor->process(cloud_b_context);
        require(std::any_of(cloud_b_left.begin(), cloud_b_left.end(),
                    [](float value) { return std::abs(value) > 1e-7F; }),
                "Cloud B remains audible with empty Cloud A slot");
        DeviceInstanceState cloud_b_captured;
        require(cloud_b_processor->capture_state(cloud_b_captured, error) &&
                    cloud_b_captured.assets == cloud_b_state.assets,
                "empty Cloud A slot survives state capture");
        cloud_b_processor->deactivate();

        auto synchronized_state = production_state;
        synchronized_state.instance = {106};
        for (auto &value : synchronized_state.parameter_values) {
            if (value.id.value == "cloud-b-enabled") value.value = 0.0F;
            if (value.id.value == "cloud-balance") value.value = -1.0F;
            if (value.id.value == "cloud-a-density-sync") value.value = 2.0F;
            if (value.id.value == "cloud-a-duration") value.value = 250.0F;
            if (value.id.value == "attack") value.value = 0.001F;
            if (value.id.value == "decay") value.value = 0.001F;
            if (value.id.value == "sustain") value.value = 1.0F;
        }
        auto synchronized_processor = production->source_factory();
        require(synchronized_processor->prepare(production_spec,
                    synchronized_state, error), "prepare synchronized granular voice");
        synchronized_processor->activate();
        std::array<float, 1024> stopped_left{}, stopped_right{}, playing_left{}, playing_right{};
        const std::array<DeviceEvent, 1> synchronized_note{{
            {DeviceEventType::note_on, 0, 0, {106}, {1, 9, 1}, 1.0F, 60}}};
        DeviceProcessContext stopped_context{silence, silence, stopped_left,
            stopped_right, synchronized_note, {0, 0, 120.0, false}, {106}, 48000};
        synchronized_processor->process(stopped_context);
        require(std::all_of(stopped_left.begin(), stopped_left.end(),
                    [](float value) { return value == 0.0F; }),
                "tempo-synchronized cloud must pause while transport is stopped");
        DeviceProcessContext playing_context{silence, silence, playing_left,
            playing_right, {}, {1024, 0, 120.0, true}, {106}, 48000};
        synchronized_processor->process(playing_context);
        require(std::any_of(playing_left.begin(), playing_left.end(),
                    [](float value) { return std::abs(value) > 1e-7F; }),
                "tempo-synchronized cloud follows host transport");
        synchronized_processor->deactivate();
        production_processor->reset();
        production_left.fill(0); production_right.fill(0);
        const std::array<DeviceEvent, 1> no_events{{}};
        production_context.events = no_events;
        production_processor->process(production_context);
        require(std::all_of(production_left.begin(), production_left.end(),
                            [](float value) { return value == 0.0F; }),
                "panic leaves continuous generation latched off");
        production_processor->deactivate();
        std::cout << "neurogenic.granular-tests.v1 passed grains="
                  << Kernel::maximum_grains << '\n';
    } catch (const std::exception &exception) {
        std::cerr << exception.what() << '\n'; return 1;
    }
}
