#ifndef DNL_COMPAT_LINUX_MODULE_H
#define DNL_COMPAT_LINUX_MODULE_H

/*
 * Initial Linux module metadata compatibility.
 * This header only emits standard .modinfo strings and entry-point names.
 * It is not a replacement for the full Linux <linux/module.h> API.
 */
#define __DNL_JOIN2(a, b) a##b
#define __DNL_JOIN(a, b) __DNL_JOIN2(a, b)
#define MODULE_INFO(tag, info) \
    static const char __DNL_JOIN(__dnl_modinfo_, __COUNTER__)[] \
    __attribute__((used, section(".modinfo"))) = #tag "=" info
#define MODULE_LICENSE(value) MODULE_INFO(license, value)
#define MODULE_AUTHOR(value) MODULE_INFO(author, value)
#define MODULE_DESCRIPTION(value) MODULE_INFO(description, value)
#define MODULE_VERSION(value) MODULE_INFO(version, value)
#define MODULE_ALIAS(value) MODULE_INFO(alias, value)
#define MODULE_IMPORT_NS(namespace_name) MODULE_INFO(import_ns, #namespace_name)
#define MODULE_FIRMWARE(value) MODULE_INFO(firmware, value)
#define MODULE_DEVICE_TABLE(type, name)

/*
 * DNX module export records. The loader applies their ELF relocations before
 * publishing them. These are deliberately DNX-scoped, not Linux __ksymtab
 * binary-compatible records.
 */
struct dnl_module_export_record {
    const char *name;
    const void *address;
};
#define __DNL_EXPORT(symbol, section_name) \
    static const struct dnl_module_export_record \
    __DNL_JOIN(__dnl_export_, __COUNTER__) \
    __attribute__((used, section(section_name))) = { #symbol, (const void *)&(symbol) }
#define EXPORT_SYMBOL(symbol) __DNL_EXPORT(symbol, ".dnl_export")
#define EXPORT_SYMBOL_GPL(symbol) __DNL_EXPORT(symbol, ".dnl_export_gpl")

typedef int (*dnl_linux_module_init_fn)(void);
typedef void (*dnl_linux_module_exit_fn)(void);

#define module_init(function) \
    int init_module(void) { return (function)(); }
#define module_exit(function) \
    void cleanup_module(void) { (function)(); }

#endif
