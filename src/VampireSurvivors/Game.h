#pragma once
#include <cmath>

// Finds the game's code and objects by class and method name, so an update that only moves code
// around does not break the fix.

struct Il2CppClass;
struct Il2CppImage;
struct Il2CppAssembly;
struct Il2CppDomain;
struct Il2CppObject;
struct Il2CppType;
struct FieldInfo;
struct MethodInfo
{
    void* code;
};

static HMODULE g_gameAssembly;

static Il2CppDomain* (*il2cpp_domain_get)();
static const Il2CppAssembly** (*il2cpp_domain_get_assemblies)(const Il2CppDomain* domain, size_t* count);
static const Il2CppImage* (*il2cpp_assembly_get_image)(const Il2CppAssembly* assembly);
static Il2CppClass* (*il2cpp_class_from_name)(const Il2CppImage* image, const char* nameSpace, const char* name);
static const MethodInfo* (*il2cpp_class_get_method_from_name)(Il2CppClass* klass, const char* name, int argCount);
static FieldInfo* (*il2cpp_class_get_field_from_name)(Il2CppClass* klass, const char* name);
static size_t (*il2cpp_field_get_offset)(FieldInfo* field);
static void (*il2cpp_field_static_set_value)(FieldInfo* field, void* value);
static Il2CppObject* (*il2cpp_runtime_invoke)(const MethodInfo* method, void* self, void** args, Il2CppObject** exception);
static const Il2CppType* (*il2cpp_class_get_type)(Il2CppClass* klass);
static Il2CppObject* (*il2cpp_type_get_object)(const Il2CppType* type);
static const MethodInfo* (*il2cpp_class_get_methods)(Il2CppClass* klass, void** iterator);
static const char* (*il2cpp_method_get_name)(const MethodInfo* method);
static unsigned int (*il2cpp_method_get_param_count)(const MethodInfo* method);
static const Il2CppType* (*il2cpp_method_get_param)(const MethodInfo* method, unsigned int index);
static char* (*il2cpp_type_get_name)(const Il2CppType* type);
static Il2CppObject* (*il2cpp_string_new)(const char* text);
static Il2CppObject* (*il2cpp_array_new)(Il2CppClass* elementClass, size_t length);
static Il2CppObject* (*il2cpp_object_new)(Il2CppClass* klass);
static void* (*il2cpp_gchandle_new)(void* object, bool pinned);
static void (*il2cpp_gchandle_free)(void* handle);
static void* (*il2cpp_resolve_icall)(const char* name);

static bool LoadApi()
{
    struct Import
    {
        void* target;
        const char* name;
    };
    const Import imports[] = {
        { &il2cpp_domain_get, "il2cpp_domain_get" },
        { &il2cpp_domain_get_assemblies, "il2cpp_domain_get_assemblies" },
        { &il2cpp_assembly_get_image, "il2cpp_assembly_get_image" },
        { &il2cpp_class_from_name, "il2cpp_class_from_name" },
        { &il2cpp_class_get_method_from_name, "il2cpp_class_get_method_from_name" },
        { &il2cpp_class_get_field_from_name, "il2cpp_class_get_field_from_name" },
        { &il2cpp_field_get_offset, "il2cpp_field_get_offset" },
        { &il2cpp_field_static_set_value, "il2cpp_field_static_set_value" },
        { &il2cpp_runtime_invoke, "il2cpp_runtime_invoke" },
        { &il2cpp_class_get_type, "il2cpp_class_get_type" },
        { &il2cpp_type_get_object, "il2cpp_type_get_object" },
        { &il2cpp_class_get_methods, "il2cpp_class_get_methods" },
        { &il2cpp_method_get_name, "il2cpp_method_get_name" },
        { &il2cpp_method_get_param_count, "il2cpp_method_get_param_count" },
        { &il2cpp_method_get_param, "il2cpp_method_get_param" },
        { &il2cpp_type_get_name, "il2cpp_type_get_name" },
        { &il2cpp_string_new, "il2cpp_string_new" },
        { &il2cpp_array_new, "il2cpp_array_new" },
        { &il2cpp_object_new, "il2cpp_object_new" },
        { &il2cpp_gchandle_new, "il2cpp_gchandle_new" },
        { &il2cpp_gchandle_free, "il2cpp_gchandle_free" },
        { &il2cpp_resolve_icall, "il2cpp_resolve_icall" },
    };

    for (const Import& import : imports)
    {
        FARPROC address = GetProcAddress(g_gameAssembly, import.name);
        if (address == nullptr)
        {
            Log("%s is missing from GameAssembly.dll. Nothing in the game was changed.", import.name);
            return false;
        }

        *(FARPROC*)import.target = address;
    }

    return true;
}

static Il2CppClass* FindClass(const char* nameSpace, const char* name)
{
    size_t count = 0;
    const Il2CppAssembly** assemblies = il2cpp_domain_get_assemblies(il2cpp_domain_get(), &count);
    for (size_t i = 0; i < count; i++)
    {
        Il2CppClass* klass = il2cpp_class_from_name(il2cpp_assembly_get_image(assemblies[i]), nameSpace, name);
        if (klass != nullptr) return klass;
    }

    Log("Class %s.%s not found.", nameSpace, name);
    return nullptr;
}

static const MethodInfo* FindMethod(const char* nameSpace, const char* className, const char* name, int argCount)
{
    Il2CppClass* klass = FindClass(nameSpace, className);
    if (klass == nullptr) return nullptr;

    const MethodInfo* method = il2cpp_class_get_method_from_name(klass, name, argCount);
    if (method == nullptr || method->code == nullptr)
    {
        Log("Method %s.%s not found.", className, name);
        return nullptr;
    }

    return method;
}

// Picks the overload that has the named type at one of its arguments.
static const MethodInfo* FindMethodTaking(const char* nameSpace, const char* className, const char* name, int argCount, int arg, const char* argType)
{
    Il2CppClass* klass = FindClass(nameSpace, className);
    void* iterator = nullptr;
    while (klass != nullptr)
    {
        const MethodInfo* method = il2cpp_class_get_methods(klass, &iterator);
        if (method == nullptr) break;
        if (strcmp(il2cpp_method_get_name(method), name) != 0 || il2cpp_method_get_param_count(method) != (unsigned int)argCount) continue;
        if (method->code != nullptr && strcmp(il2cpp_type_get_name(il2cpp_method_get_param(method, arg)), argType) == 0) return method;
    }

    Log("Method %s.%s taking %s not found.", className, name, argType);
    return nullptr;
}

static int FieldOffset(const char* nameSpace, const char* className, const char* name)
{
    Il2CppClass* klass = FindClass(nameSpace, className);
    FieldInfo* field = klass != nullptr ? il2cpp_class_get_field_from_name(klass, name) : nullptr;
    if (field == nullptr)
    {
        Log("Field %s.%s not found.", className, name);
        return -1;
    }

    return (int)il2cpp_field_get_offset(field);
}

static Il2CppObject* TypeOf(const char* nameSpace, const char* name)
{
    Il2CppClass* klass = FindClass(nameSpace, name);
    return klass != nullptr ? il2cpp_type_get_object(il2cpp_class_get_type(klass)) : nullptr;
}

// Lets a method found by name go through InstallFeature like any other target.
static Target At(const char* name, void* code)
{
    Target target = {};
    target.name = name;
    target.at = (BYTE*)code;
    target.matches = code != nullptr ? 1 : 0;
    return target;
}

static Target At(const char* name, const MethodInfo* method)
{
    return At(name, method != nullptr ? method->code : nullptr);
}

static Il2CppObject* Call(const MethodInfo* method, void* self, void* arg0 = nullptr, void* arg1 = nullptr, void* arg2 = nullptr,
    void* arg3 = nullptr, void* arg4 = nullptr, void* arg5 = nullptr)
{
    if (method == nullptr) return nullptr;
    void* args[] = { arg0, arg1, arg2, arg3, arg4, arg5 };
    Il2CppObject* exception = nullptr;
    Il2CppObject* result = il2cpp_runtime_invoke(method, self, args, &exception);
    return exception == nullptr ? result : nullptr;
}

// Value types come back boxed, with the value after the object header.
template <typename T>
static T CallValue(const MethodInfo* method, void* self = nullptr)
{
    Il2CppObject* boxed = Call(method, self);
    return boxed != nullptr ? *(T*)((char*)boxed + 0x10) : T();
}

template <typename T>
static T& Field(void* object, int offset)
{
    return *(T*)((char*)object + offset);
}

// Unity empties this pointer when it destroys an object that the game still refers to.
static bool Exists(void* object)
{
    return object != nullptr && Field<void*>(object, 0x10) != nullptr;
}

static void TextOf(Il2CppObject* text, char* out, int size)
{
    out[0] = '\0';
    if (text == nullptr) return;
    int written = WideCharToMultiByte(CP_UTF8, 0, (wchar_t*)((char*)text + 0x14), Field<int>(text, 0x10), out, size - 1, nullptr, nullptr);
    out[written] = '\0';
}

static int ArrayLength(Il2CppObject* array)
{
    return array != nullptr ? (int)Field<size_t>(array, 0x18) : 0;
}

static void* ArrayItem(Il2CppObject* array, int index)
{
    return ((void**)((char*)array + 0x20))[index];
}

static const MethodInfo* g_findAllOfType;

static Il2CppObject* FindAllOfType(Il2CppObject* type)
{
    if (type == nullptr) return nullptr;
    int activeOnly = 0;
    int unsorted = 0;
    return Call(g_findAllOfType, nullptr, type, &activeOnly, &unsorted);
}
