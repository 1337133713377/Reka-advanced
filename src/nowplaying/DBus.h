// Le strict nécessaire de libdbus, chargée à l'exécution : elle n'est requise ni pour compiler ni pour lancer
// l'application. Ces fonctions sont les mêmes depuis D-Bus 1.0.
#pragma once

#include <dlfcn.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace c1202::dbus
{
struct Connection;
struct Message;
struct alignas (std::max_align_t) Iterator { unsigned char opaque[128]; }; // DBusMessageIter en occupe 72
struct Error
{
    const char *name = nullptr, *message = nullptr;
    unsigned int flags = 1; // DBUS_ERROR_INIT
    void* padding = nullptr;
};

struct Api
{
    Connection* (*connection_open_private) (const char* address, Error*) = nullptr;
    unsigned (*bus_register) (Connection*, Error*) = nullptr;
    void (*connection_set_exit_on_disconnect) (Connection*, unsigned) = nullptr;
    void (*connection_close) (Connection*) = nullptr;
    void (*connection_unref) (Connection*) = nullptr;
    Message* (*connection_pop_message) (Connection*) = nullptr;
    Message* (*connection_send_with_reply_and_block) (Connection*, Message*, int timeoutMs, Error*) = nullptr;
    void (*error_free) (Error*) = nullptr;
    Message* (*message_new_method_call) (const char* destination, const char* path, const char* interface, const char* method) = nullptr;
    void (*message_unref) (Message*) = nullptr;
    void (*message_iter_init_append) (Message*, Iterator*) = nullptr;
    unsigned (*message_iter_append_basic) (Iterator*, int type, const void*) = nullptr;
    unsigned (*message_iter_init) (Message*, Iterator*) = nullptr;
    int (*message_iter_get_arg_type) (Iterator*) = nullptr;
    void (*message_iter_get_basic) (Iterator*, void*) = nullptr;
    void (*message_iter_recurse) (Iterator*, Iterator*) = nullptr;
    unsigned (*message_iter_next) (Iterator*) = nullptr;

    void* library = nullptr;
    template <typename Function>
    bool bind (Function& f, const char* name) const { return (f = reinterpret_cast<Function> (dlsym (library, name))) != nullptr; }

    static const Api* load() // nullptr : absente
    {
        static const Api api = []
        {
            Api a;
            a.library = dlopen ("libdbus-1.so.3", RTLD_NOW | RTLD_LOCAL);
            if (a.library == nullptr)
                return a;
            const bool ok = a.bind (a.connection_open_private, "dbus_connection_open_private") && a.bind (a.bus_register, "dbus_bus_register")
                && a.bind (a.connection_set_exit_on_disconnect, "dbus_connection_set_exit_on_disconnect")
                && a.bind (a.connection_close, "dbus_connection_close") && a.bind (a.connection_unref, "dbus_connection_unref") && a.bind (a.connection_pop_message, "dbus_connection_pop_message")
                && a.bind (a.connection_send_with_reply_and_block, "dbus_connection_send_with_reply_and_block") && a.bind (a.error_free, "dbus_error_free")
                && a.bind (a.message_new_method_call, "dbus_message_new_method_call") && a.bind (a.message_unref, "dbus_message_unref")
                && a.bind (a.message_iter_init_append, "dbus_message_iter_init_append") && a.bind (a.message_iter_append_basic, "dbus_message_iter_append_basic")
                && a.bind (a.message_iter_init, "dbus_message_iter_init") && a.bind (a.message_iter_get_arg_type, "dbus_message_iter_get_arg_type")
                && a.bind (a.message_iter_get_basic, "dbus_message_iter_get_basic") && a.bind (a.message_iter_recurse, "dbus_message_iter_recurse")
                && a.bind (a.message_iter_next, "dbus_message_iter_next");
            unsigned (*useThreads)() = nullptr; // PipeWire peut s'en servir au même moment, dans un autre thread
            if (! ok || ! a.bind (useThreads, "dbus_threads_init_default") || useThreads() == 0)
                a.library = nullptr;
            return a;
        }();
        return api.library != nullptr ? &api : nullptr;
    }
};

// Bus de la session. Vide s'il n'y en a pas : libdbus, livrée à elle-même, en lancerait un.
inline std::string sessionAddress()
{
    if (const auto* address = std::getenv ("DBUS_SESSION_BUS_ADDRESS"); address != nullptr && *address != 0)
        return address;
    const auto* runtime = std::getenv ("XDG_RUNTIME_DIR");
    return runtime != nullptr && *runtime != 0 ? std::string ("unix:path=") + runtime + "/bus" : std::string();
}

struct Failure : std::runtime_error { using std::runtime_error::runtime_error; };

// Une réponse, quelle que soit sa forme : texte ou nombre, liste, dictionnaire à clés de texte.
struct Value
{
    std::string text;
    bool flag = false;
    std::vector<Value> list;
    std::map<std::string, Value> fields;

    const Value& operator[] (const std::string& key) const
    {
        static const Value nothing;
        const auto it = fields.find (key);
        return it != fields.end() ? it->second : nothing;
    }
};

class Bus
{
public:
    Bus (const Api& a, const std::string& address) : api (a)
    {
        Error error;
        connection = api.connection_open_private (address.c_str(), &error);
        if (connection == nullptr)
            fail (error);
        api.connection_set_exit_on_disconnect (connection, 0);
        if (api.bus_register (connection, &error) == 0)
        {
            release();
            fail (error);
        }
    }
    ~Bus() { release(); }
    Bus (const Bus&) = delete;
    Bus& operator= (const Bus&) = delete;

    // Appelle une méthode dont les arguments sont des textes. Lève Failure si elle échoue ou ne répond pas.
    Value call (const std::string& destination, const char* path, const char* interface, const char* method, const std::vector<std::string>& arguments = {})
    {
        while (auto* late = api.connection_pop_message (connection)) // réponse arrivée après le délai, annonce du bus
            api.message_unref (late);
        const MessagePtr message (api.message_new_method_call (destination.c_str(), path, interface, method), api.message_unref);
        if (message == nullptr)
            throw Failure ("mémoire insuffisante");
        Iterator writer;
        api.message_iter_init_append (message.get(), &writer);
        for (const auto& argument : arguments)
        {
            const auto* text = argument.c_str();
            api.message_iter_append_basic (&writer, 's', &text);
        }
        Error error;
        const MessagePtr reply (api.connection_send_with_reply_and_block (connection, message.get(), 1500, &error), api.message_unref);
        if (reply == nullptr)
            fail (error);
        Iterator reader;
        return api.message_iter_init (reply.get(), &reader) != 0 ? read (reader) : Value {};
    }

private:
    using MessagePtr = std::unique_ptr<Message, void (*) (Message*)>;

    [[noreturn]] void fail (Error& error) const
    {
        const std::string text = error.message != nullptr ? error.message : "D-Bus ne répond pas";
        api.error_free (&error);
        throw Failure (text);
    }

    void release()
    {
        api.connection_close (connection);
        api.connection_unref (connection);
    }

    Value read (Iterator& at) const
    {
        Value value;
        switch (const int type = api.message_iter_get_arg_type (&at); type)
        {
            case 's': case 'o': case 'g':
            {
                const char* text = nullptr;
                api.message_iter_get_basic (&at, &text);
                value.text = text;
                break;
            }
            case 'b':
            {
                std::uint32_t on = 0;
                api.message_iter_get_basic (&at, &on);
                value.flag = on != 0;
                break;
            }
            case 'v': case 'r':
            {
                Iterator inside;
                api.message_iter_recurse (&at, &inside);
                if (type == 'v')
                    return read (inside);
                for (; api.message_iter_get_arg_type (&inside) != 0; api.message_iter_next (&inside))
                    value.list.push_back (read (inside));
                break;
            }
            case 'a':
            {
                Iterator inside;
                api.message_iter_recurse (&at, &inside);
                for (int item = 0; (item = api.message_iter_get_arg_type (&inside)) != 0; api.message_iter_next (&inside))
                    if (item == 'e')
                    {
                        Iterator entry;
                        api.message_iter_recurse (&inside, &entry);
                        const auto key = read (entry).text;
                        api.message_iter_next (&entry);
                        value.fields[key] = read (entry);
                    }
                    else if (item != 'y') // des octets : rien pour nous
                        value.list.push_back (read (inside));
                break;
            }
            default: break; // nombres : inutiles ici
        }
        return value;
    }

    const Api& api;
    Connection* connection = nullptr;
};
} // namespace c1202::dbus
