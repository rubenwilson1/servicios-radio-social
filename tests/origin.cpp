#include "../src/origin.h"
#include <iostream>
int main() {
    const std::wstring_view allow[] = {L"https://web.whatsapp.com", L"https://web.whatsapp.com/", L"https://web.whatsapp.com/?h=1"};
    const std::wstring_view deny[] = {L"about:blank", L"https://whatsapp.com/", L"http://web.whatsapp.com/", L"https://web.whatsapp.com.example.net/", L"https://web.whatsapp.com@elsewhere.net/", L"https://web.whatsapp.com:8000/",L"https://web.whatsapp.com\\@elsewhere.net/",L"https://web.whatsapp.com /",L"https://web.whatsap\np.com/"};
    for (auto url : allow) if (!IsWhatsAppUrl(url)) return 1;
    for (auto url : deny) if (IsWhatsAppUrl(url)) return 2;
    std::cout << "12 origin tests passed\n";
}
