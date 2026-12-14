#include "../src/demo_provider.h"
#include <iostream>
int main() {
  social::DemoProvider provider;
  const auto capabilities = provider.GetCapabilities();
  if (capabilities.live || capabilities.status || capabilities.calls) return 1;
  if (provider.Profiles().size() != 2 || !provider.Chats(3).empty()) return 2;
  if (provider.AppendLocalExample(3, 1, L"never") || provider.AppendLocalExample(1, 99, L"never")) return 3;
  const auto before = provider.Chats(1)[0].messages.size();
  if (!provider.AppendLocalExample(1, 1, L"personal") || provider.Chats(1)[0].messages.size() != before + 1 || provider.Chats(2)[0].messages.size() != 1) return 4;
  social::Drafts drafts;
  drafts.Save(1, 1, L"personal"); drafts.Save(2, 1, L"radio"); drafts.Save(1, 2, L"another chat");
  if (drafts.Load(1, 1) != L"personal" || drafts.Load(2, 1) != L"radio" || drafts.Load(1, 2) != L"another chat") return 5;
  drafts.Save(1, 1, L"");
  if (!drafts.Load(1, 1).empty() || drafts.Load(2, 1) != L"radio") return 6;
  using social::Action;
  using social::Kind;
  using social::Message;
  const auto has = [](const Message& message, Action action) {
      const auto actions = social::MessageActions(message);
      return std::find(actions.begin(), actions.end(), action) != actions.end();
  };
  const Message received{L"one", Kind::Text};
  if (!has(received, Action::Copy) || !has(received, Action::Report) || has(received, Action::Edit)) return 7;
  const Message own{L"two", Kind::Text, true, false, true, true};
  if (!has(own, Action::Edit) || !has(own, Action::Info) || !has(own, Action::DeleteEveryone) || has(own, Action::Report)) return 8;
  Message group{L"three", Kind::Audio, false, true, false, false, false};
  if (!has(group, Action::PrivateReply) || !has(group, Action::Play) || has(group, Action::Copy) || has(group, Action::Pin)) return 9;
  group.canPin = true; group.starred = true; group.pinned = true; group.reacted = true;
  if (!has(group, Action::Unpin) || !has(group, Action::Unstar) || !has(group, Action::RemoveReaction) || has(group, Action::Pin)) return 10;
  for (auto kind : {Kind::Image, Kind::Video, Kind::File}) {
      if (!has({L"media", kind}, Action::Save) || !has({L"media", kind}, Action::Open)) return 11;
  }
  if (!has({L"url", Kind::Link}, Action::CopyLink)) return 12;
  for (auto kind : {Kind::ViewOnce, Kind::Deleted}) {
      for (auto action : {Action::Save, Action::Copy, Action::Open, Action::Forward, Action::Pin})
          if (has({L"restricted", kind}, action)) return 13;
  }
  std::cout << "Demo capabilities, scoped chat mutation, and independent drafts, and contextual action rules passed\n";
}
