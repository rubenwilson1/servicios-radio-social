#pragma once
#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include "message_actions.h"

namespace social {
using Id = unsigned;
struct Profile { Id id; std::wstring label; };
struct Chat { Id id; std::wstring label; std::vector<Message> messages; };
struct Capabilities { bool live = false, status = false, calls = false; };
class Provider {
public:
    virtual ~Provider() = default;
    virtual Capabilities GetCapabilities() const = 0;
    virtual std::vector<Profile> Profiles() const = 0;
    virtual std::vector<Chat> Chats(Id profile) const = 0;
    virtual bool AppendLocalExample(Id profile, Id chat, const std::wstring& text) = 0;
};
class DemoProvider final : public Provider {
    // Deliberately overlapping chat IDs prove that profile IDs scope every call.
    std::map<Id, std::vector<Chat>> chats_ {
        {1, {{1, L"Estudio", {{L"Estudio: prueba de sonido a las seis."}, {L"Producción: nota de voz de prueba", Kind::Audio, false, true}, {L"Tú (simulado): la escaleta está lista.", Kind::Text, true, true, true, true}, {L"Estudio: imagen de prueba", Kind::Image}, {L"Estudio: archivo de una sola visualización de prueba", Kind::ViewOnce}, {L"Mensaje borrado de prueba", Kind::Deleted}}}, {2, L"Producción", {{L"Producción: la escaleta de ejemplo está lista."}}}}},
        {2, {{1, L"Equipo de la radio", {{L"Equipo: prueba de la cuenta Radio."}}}, {2, L"Continuidad", {{L"Continuidad: mensaje ficticio de ejemplo."}}}}}
    };
public:
    Capabilities GetCapabilities() const override { return {}; }
    std::vector<Profile> Profiles() const override { return {{1, L"Personal"}, {2, L"Radio"}}; }
    std::vector<Chat> Chats(Id profile) const override {
        const auto it = chats_.find(profile);
        return it == chats_.end() ? std::vector<Chat>{} : it->second;
    }
    bool AppendLocalExample(Id profile, Id chat, const std::wstring& text) override {
        const auto p = chats_.find(profile);
        if (p == chats_.end() || text.empty()) return false;
        const auto item = std::find_if(p->second.begin(), p->second.end(), [=](const auto& x) { return x.id == chat; });
        if (item == p->second.end()) return false;
        item->messages.push_back({L"Tú (simulado): " + text, Kind::Text, true, false, true, true});
        return true;
    }
};
class Drafts {
    std::map<std::pair<Id, Id>, std::wstring> values_;
public:
    void Save(Id profile, Id chat, std::wstring text) {
        if (!profile || !chat) return;
        if (text.empty()) values_.erase({profile, chat});
        else values_[{profile, chat}] = std::move(text);
    }
    std::wstring Load(Id profile, Id chat) const {
        const auto it = values_.find({profile, chat});
        return it == values_.end() ? L"" : it->second;
    }
};
}
