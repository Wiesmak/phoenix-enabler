#include <android/log.h>
#include <link.h>
#include <cstdint>
#include <cstring>
#include <set>
#include <string_view>
#include <atomic>

#define TAG "PhoenixUnlock"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, TAG, __VA_ARGS__)

using HookFunType = int (*)(void*, void*, void**);
using UnhookFunType = int (*)(void*);
using NativeOnModuleLoaded = void (*)(const char*, void*);

struct NativeAPIEntries {
    uint32_t version;
    HookFunType hook_func;
    UnhookFunType unhook_func;
};

static HookFunType hook_func = nullptr;
static void* original = nullptr;
static std::atomic_bool installing{false};
static std::atomic_bool installed{false};

static constexpr std::string_view EXPERIMENT =
    "2026-11-phoenix-app-access";

static bool is_target(std::string_view name) {
    return name == "libapp.so" ||
           name.ends_with("/libapp.so");
}

// Rust Option<bool>::Some(true), as encoded in
// the ARM64 builds supported by Sunbird.
extern "C" uint64_t always_allow() {
    LOGI("Native access evaluator invoked");
    return 1;
}

// Find the containing function using .eh_frame_hdr.
// Handles the common ELF64 DWARF encoding used here.
static uintptr_t function_start(
    const dl_phdr_info* info,
    uintptr_t address
) {
    for (int i = 0; i < info->dlpi_phnum; ++i) {
        const auto& ph = info->dlpi_phdr[i];

        if (ph.p_type != PT_GNU_EH_FRAME ||
            ph.p_memsz < 12) continue;

        auto base = info->dlpi_addr + ph.p_vaddr;
        auto hdr = reinterpret_cast<const uint8_t*>(base);

        // Version 1, pcrel/sdata4, udata4,
        // datarel/sdata4 table.
        if (hdr[0] != 1    ||
            hdr[1] != 0x1b ||
            hdr[2] != 0x03 ||
            hdr[3] != 0x3b) continue;

        uint32_t count;
        memcpy(&count, hdr + 8, sizeof(count));

        if (count > (ph.p_memsz - 12) / 8)
            continue;

        uintptr_t result = 0;
        uint32_t low = 0;
        uint32_t high = count;

        while (low < high) {
            uint32_t mid = low + (high - low) / 2;

            int32_t offset;
            memcpy(&offset, hdr + 12 + mid * 8, 4);

            uintptr_t start = base + offset;

            if (start <= address) {
                result = start;
                low = mid + 1;
            } else {
                high = mid;
            }
        }

        return result;
    }

    return 0;
}

static uintptr_t locate_evaluator(
    const dl_phdr_info* info
) {
    std::set<uintptr_t> strings;
    std::set<uintptr_t> descriptors;
    std::set<uintptr_t> functions;

    // 1. Find experiment strings in all readable
    // ELF load segments, including executable ones.
    for (int i = 0; i < info->dlpi_phnum; ++i) {
        const auto& ph = info->dlpi_phdr[i];

        if (ph.p_type != PT_LOAD ||
            !(ph.p_flags & PF_R)) {
            continue;
        }

        const uintptr_t base =
            info->dlpi_addr + ph.p_vaddr;

        const std::string_view bytes(
            reinterpret_cast<const char*>(base),
            ph.p_filesz
        );

        size_t pos = bytes.find(EXPERIMENT);

        while (pos != std::string_view::npos) {
            strings.insert(base + pos);

            LOGI("Experiment string RVA: 0x%llx",
                 static_cast<unsigned long long>(
                     base + pos - info->dlpi_addr
                 ));

            pos = bytes.find(EXPERIMENT, pos + 1);
        }
    }

    LOGI("Experiment strings found: %zu", strings.size());

    if (strings.empty())
        return 0;

    // 2. Find Rust &str descriptors: { pointer, length }.
    for (int i = 0; i < info->dlpi_phnum; ++i) {
        const auto& ph = info->dlpi_phdr[i];

        if (ph.p_type != PT_LOAD ||
            !(ph.p_flags & PF_R) ||
            (ph.p_flags & PF_X)) continue;

        auto base = info->dlpi_addr + ph.p_vaddr;

        for (size_t pos = 0;
             pos + 16 <= ph.p_memsz;
             pos += 8) {

            uintptr_t pointer;
            uint64_t length;

            memcpy(&pointer,
                   reinterpret_cast<void*>(base + pos), 8);

            memcpy(&length,
                   reinterpret_cast<void*>(base + pos + 8), 8);

            if (length == EXPERIMENT.size() &&
                strings.contains(pointer)) {

                descriptors.insert(base + pos);
            }
        }
    }

    LOGI("Experiment descriptors found: %zu",
         descriptors.size());

    if (descriptors.empty())
        return 0;

    // 3. Find ARM64 ADRP + ADD/LDR references.
    for (int i = 0; i < info->dlpi_phnum; ++i) {
        const auto& ph = info->dlpi_phdr[i];

        if (ph.p_type != PT_LOAD ||
            !(ph.p_flags & PF_R) ||
            !(ph.p_flags & PF_X)) continue;

        auto base = info->dlpi_addr + ph.p_vaddr;
        auto code = reinterpret_cast<const uint32_t*>(base);
        size_t count = ph.p_memsz / 4;

        for (size_t j = 0; j < count; ++j) {
            uint32_t insn = code[j];

            // ADRP
            if ((insn & 0x9F000000) != 0x90000000)
                continue;

            int64_t imm =
                ((insn >> 29) & 3) |
                (((insn >> 5) & 0x7FFFF) << 2);

            if (imm & (1 << 20))
                imm -= 1 << 21;

            uintptr_t pc = base + j * 4;
            uintptr_t page =
                (pc & ~uintptr_t(0xFFF)) + imm * 4096;

            unsigned reg = insn & 31;

            for (size_t k = 1;
                 k <= 4 && j + k < count;
                 ++k) {

                uint32_t next = code[j + k];

                if (((next >> 5) & 31) != reg)
                    continue;

                uintptr_t offset =
                    (next >> 10) & 0xFFF;

                uintptr_t target;

                if ((next & 0xFFC00000) == 0x91000000) {
                    // ADD immediate
                    target = page + offset;
                } else if (
                    (next & 0xFFC00000) == 0xF9400000
                ) {
                    // LDR Xt, [Xn, #imm]
                    target = page + offset * 8;
                } else {
                    continue;
                }

                if (descriptors.contains(target)) {
                    uintptr_t start =
                        function_start(info, pc);

                    if (start >= base && start <= pc)
                        functions.insert(start);
                }
            }
        }
    }

    // Never hook an ambiguous result.
    if (functions.size() != 1) {
        LOGE("Access evaluator candidates: %zu",
             functions.size());
        return 0;
    }

    return *functions.begin();
}

static int inspect_library(
    dl_phdr_info* info,
    size_t,
    void* opaque
) {
    if (!info->dlpi_name || !is_target(info->dlpi_name))
        return 0;

    LOGI("Scanning %s", info->dlpi_name);

    uintptr_t address = locate_evaluator(info);

    if (!address)
        return 0;

    *static_cast<uintptr_t*>(opaque) = address;

    LOGI("Access evaluator RVA: 0x%llx",
         static_cast<unsigned long long>(
             address - info->dlpi_addr
         ));

    return 1;
}

static void install_hook() {
    if (installed.load() || !hook_func)
        return;

    if (installing.exchange(true))
        return;

    uintptr_t address = 0;

    dl_iterate_phdr(inspect_library, &address);

    if (address) {
        int result = hook_func(
            reinterpret_cast<void*>(address),
            reinterpret_cast<void*>(always_allow),
            &original
        );

        if (result == 0) {
            installed.store(true);
            LOGI("Phoenix access evaluator hooked");
        } else {
            LOGE("Native hook failed: %d", result);
        }
    }

    installing.store(false);
}

static void on_library_loaded(
    const char* name,
    void*
) {
    if (!name ||
        installed.load() ||
        !is_target(name)) {
        return;
    }

    LOGI("Target library loaded: %s", name);
    install_hook();
}

extern "C"
[[gnu::visibility("default")]]
[[gnu::used]]
NativeOnModuleLoaded native_init(
    const NativeAPIEntries* entries
) {
    if (!entries || !entries->hook_func)
        return nullptr;

    hook_func = entries->hook_func;

    LOGI("LSPosed native API initialized");

    // Also handle libraries that are already loaded.
    install_hook();

    return on_library_loaded;
}