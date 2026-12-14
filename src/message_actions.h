#pragma once
#include <vector>
#include <string>
namespace social {
enum class Kind { Text, Audio, Image, Video, File, Link, Deleted, ViewOnce };
enum class Action { Reply, PrivateReply, React, RemoveReaction, Forward, Copy, CopyLink, Star, Unstar, Pin, Unpin, Edit, Info, Play, Open, Save, DeleteLocal, DeleteEveryone, Report, Select };
struct Message {
    std::wstring label;
    Kind kind = Kind::Text;
    bool own = false, group = false, recent = false, deleteAllowed = false, canPin = true;
    bool starred = false, pinned = false, reacted = false;
};
inline std::vector<Action> MessageActions(const Message& m) {
    using A = Action;
    if (m.kind == Kind::Deleted) return {A::DeleteLocal, A::Select};
    std::vector<A> out{A::Reply};
    if (m.group && !m.own) out.push_back(A::PrivateReply);
    out.push_back(m.reacted ? A::RemoveReaction : A::React);
    if (m.kind != Kind::ViewOnce) {
        out.push_back(A::Forward);
        if (m.kind == Kind::Text || m.kind == Kind::Link) out.push_back(A::Copy);
        if (m.kind == Kind::Link) out.push_back(A::CopyLink);
        out.push_back(m.starred ? A::Unstar : A::Star);
        if (m.canPin) out.push_back(m.pinned ? A::Unpin : A::Pin);
    }
    if (m.own && m.recent && (m.kind == Kind::Text || m.kind == Kind::Link)) out.push_back(A::Edit);
    if (m.own) out.push_back(A::Info);
    if (m.kind == Kind::Audio) out.push_back(A::Play);
    if (m.kind == Kind::Image || m.kind == Kind::Video || m.kind == Kind::File) out.insert(out.end(), {A::Open, A::Save});
    out.push_back(A::DeleteLocal);
    if (m.deleteAllowed) out.push_back(A::DeleteEveryone);
    if (!m.own) out.push_back(A::Report);
    out.push_back(A::Select);
    return out;
}
}
