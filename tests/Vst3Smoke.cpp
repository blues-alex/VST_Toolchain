#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <travesty/factory.h>
#include <travesty/audio_processor.h>
#include <travesty/component.h>
#include <travesty/edit_controller.h>
#include "dsp/Oversampling2x.hpp"
#include <algorithm>

static bool check2x(v3_plugin_factory& api, void* factory, const v3_tuid id, unsigned extraMs)
{
    void* instance = nullptr;
    if (api.create_instance(factory, id, v3_component_iid, &instance) != V3_OK || !instance) return false;
    auto component = *static_cast<v3_component_cpp**>(instance);
    const bool initialized = component->base.initialize(instance, nullptr) == V3_OK;
    void *audio = nullptr, *editor = nullptr;
    bool ok = initialized && component->query_interface(instance, v3_audio_processor_iid, &audio) == V3_OK &&
              component->query_interface(instance, v3_edit_controller_iid, &editor) == V3_OK;
    if (ok) {
        auto& proc = (*static_cast<v3_audio_processor_cpp**>(audio))->proc;
        auto& ctrl = (*static_cast<v3_edit_controller_cpp**>(editor))->ctrl;
        uint32_t latency = proc.get_latency_samples(audio), expected = dsp::oversamplingLatency;
        if (extraMs) {
            for (double rate : {44100., 48000., 96000., 192000.}) {
                v3_process_setup setup{V3_REALTIME, V3_SAMPLE_32, 512, rate};
                expected = dsp::oversamplingLatency + uint32_t(rate * extraMs / 1000);
                ok = proc.setup_processing(audio, &setup) == V3_OK;
                latency = proc.get_latency_samples(audio);
                if (!ok || latency != expected) break;
            }
        }
        const int count = ctrl.get_parameter_count(editor);
        v3_param_info info{};
        // Plugins may append new parameters after publishing the oversampling ID.
        constexpr char16_t title[] = u"Oversampling 2x";
        bool found = false;
        ok = ok && latency == expected && count > 0;
        for (int i = 0; ok && i < count; ++i) {
            info = {};
            ok = ctrl.get_parameter_info(editor, i, &info) == V3_OK && (i || !(info.flags & V3_PARAM_IS_HIDDEN));
            if (!ok || !std::equal(title, title + sizeof(title) / sizeof(*title), info.title)) continue;
            found = true;
            ok = info.step_count == 1 && info.default_normalised_value == 0 &&
                 (info.flags & V3_PARAM_CAN_AUTOMATE) && !(info.flags & V3_PARAM_IS_HIDDEN);
            break;
        }
        ok = ok && found;
        if (found) std::printf("Latency %u, parameters %d, 2x ID %u\n", latency, count, unsigned(info.param_id));
        else std::fprintf(stderr, "Expected latency %u and an Oversampling 2x parameter; latency %u, parameters %d\n",
                          expected, latency, count);
    }
    if (editor) (*static_cast<v3_edit_controller_cpp**>(editor))->unref(editor);
    if (audio) (*static_cast<v3_audio_processor_cpp**>(audio))->unref(audio);
    if (initialized) component->base.terminate(instance);
    component->unref(instance);
    return ok;
}

int main(int argc, char** argv)
{
    if (argc < 2 || argc > 4 || (argc > 2 && std::strcmp(argv[2], "--check-2x") != 0))
        return 1;
    const unsigned extraMs = argc == 4 ? unsigned(std::strtoul(argv[3], nullptr, 10)) : 0;
    void* module = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!module) {
        std::fprintf(stderr, "%s\n", dlerror());
        return 1;
    }
    auto enter = reinterpret_cast<bool (*)(void*)>(dlsym(module, "ModuleEntry"));
    auto leave = reinterpret_cast<bool (*)()>(dlsym(module, "ModuleExit"));
    auto factoryFn = reinterpret_cast<const void* (*)()>(dlsym(module, "GetPluginFactory"));
    if (!enter || !leave || !factoryFn || !enter(module)) {
        std::fprintf(stderr, "Invalid VST3 entry points: %s\n", argv[1]);
        return 1;
    }

    auto factory = static_cast<v3_plugin_factory_cpp* const*>(factoryFn());
    bool found = false;
    if (factory && *factory) {
        void* self = const_cast<v3_plugin_factory_cpp**>(factory);
        auto& api = (*factory)->v1;
        const int count = api.num_classes(self);
        for (int i = 0; i < count; ++i) {
            v3_class_info info{};
            if (api.get_class_info(self, i, &info) == V3_OK &&
                std::strcmp(info.category, "Audio Module Class") == 0 && info.name[0]) {
                std::printf("Audio module: %s\n", info.name);
                found = argc == 2 || check2x(api, self, info.class_id, extraMs);
            }
        }
        (*factory)->unref(self);
    }
    const bool exited = leave();
    dlclose(module);
    return found && exited ? 0 : 1;
}
