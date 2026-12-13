#include "../src/demo_provider.h"
#include <iostream>
int main() {
  social::DemoProvider provider;
  const auto capabilities = provider.GetCapabilities();
  if (capabilities.live || capabilities.status || capabilities.calls) return 1;
  if (provider.Profiles().size() != 2 || !provider.Chats(3).empty()) return 2;
  if (provider.AppendLocalExample(3, 1, L"never") || provider.AppendLocalExample(1, 99, L"never")) return 3;
  if (!provider.AppendLocalExample(1, 1, L"personal") || provider.Chats(1)[0].messages.size() != 2 || provider.Chats(2)[0].messages.size() != 1) return 4;
  social::Drafts drafts;
  drafts.Save(1, 1, L"personal"); drafts.Save(2, 1, L"radio"); drafts.Save(1, 2, L"another chat");
  if (drafts.Load(1, 1) != L"personal" || drafts.Load(2, 1) != L"radio" || drafts.Load(1, 2) != L"another chat") return 5;
  drafts.Save(1, 1, L"");
  if (!drafts.Load(1, 1).empty() || drafts.Load(2, 1) != L"radio") return 6;
  std::cout << "Demo capabilities, scoped chat mutation, and independent drafts passed\n";
}
