#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <travesty/factory.h>

int main(int argc, char** argv)
{
    if (argc != 2)
        return 1;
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
                found = true;
            }
        }
        (*factory)->unref(self);
    }
    const bool exited = leave();
    dlclose(module);
    return found && exited ? 0 : 1;
}
