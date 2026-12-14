#include <wx/wx.h>
#include <wx/cmdline.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>
#include <wx/snglinst.h>
#include <wx/timer.h>
#include <windows.h>
#include <shellapi.h>
#include <chrono>
#include <future>
#include <fstream>
#include <memory>
#include <system_error>
#include "updater.h"
#include "demo_provider.h"

namespace {
constexpr int GoChats = wxID_HIGHEST + 20, GoSearch = GoChats + 1, GoComposer = GoChats + 2,
              GoProfile = GoChats + 3, GoHistory = GoChats + 4, CheckUpdates = GoChats + 5, HideWindow = GoChats + 6;

class MainFrame final : public wxFrame {
public:
    MainFrame(const wxString& root, const wxString& smoke)
        : wxFrame(nullptr, wxID_ANY, L"Servicios de Radio Social", wxDefaultPosition, wxSize(980, 690)),
          root_(root), smoke_(smoke), updateTimer_(this) {
        auto* navMenu = new wxMenu;
        navMenu->Append(GoProfile, L"&Cuentas\tF6");
        navMenu->Append(GoChats, L"&Chats\tF7");
        navMenu->Append(GoSearch, L"&Buscar chats\tF8");
        navMenu->Append(GoComposer, L"&Escribir mensaje\tF9");
        navMenu->Append(GoHistory, L"&Historial\tF11");
        auto* help = new wxMenu;
        help->Append(CheckUpdates, L"&Buscar actualizaciones…\tCtrl-Alt-U");
        auto* file = new wxMenu;
        file->Append(HideWindow, L"&Ocultar ventana");
        file->Append(wxID_EXIT, L"&Salir");
        auto* menu = new wxMenuBar;
        menu->Append(file, L"&Archivo"); menu->Append(navMenu, L"&Ir a"); menu->Append(help, L"A&yuda");
        SetMenuBar(menu);
        CreateStatusBar();
        SetStatusText(L"Demostración local. No conecta con WhatsApp.");
        auto* panel = new wxPanel(this);
        auto* page = new wxBoxSizer(wxVERTICAL);
        auto* heading = new wxStaticText(panel, wxID_ANY, L"Servicios de Radio Social");
        heading->SetFont(heading->GetFont().Bold());
        page->Add(heading, 0, wxLEFT | wxRIGHT | wxTOP, 12);
        page->Add(new wxStaticText(panel, wxID_ANY, L"Demostración local con datos ficticios. Sin conexión a ninguna cuenta real."), 0, wxALL, 12);
        auto* row = new wxBoxSizer(wxHORIZONTAL);
        auto* sidebar = new wxBoxSizer(wxVERTICAL);
        auto* body = new wxBoxSizer(wxVERTICAL);
        sidebar->Add(new wxStaticText(panel, wxID_ANY, L"Cuenta de prueba (F6)"), 0, wxBOTTOM, 4);
        profiles_ = new wxChoice(panel, wxID_ANY);
        profiles_->SetName(L"Cuenta de prueba");
        for (const auto& p : provider_->Profiles()) { profiles_->Append(wxString(p.label)); profileIds_.push_back(p.id); }
        profiles_->SetSelection(0);
        sidebar->Add(profiles_, 0, wxEXPAND | wxBOTTOM, 16);
        sidebar->Add(new wxStaticText(panel, wxID_ANY, L"Navegación"), 0, wxBOTTOM, 4);
        for (const auto& cmd : std::vector<std::pair<int, wxString>>{{GoChats, L"Ir a chats (F7)"}, {GoSearch, L"Buscar chats (F8)"},
                                                                  {GoComposer, L"Escribir mensaje (F9)"}, {GoHistory, L"Leer historial (F11)"}}) {
            auto* b = new wxButton(panel, cmd.first, cmd.second);
            b->Bind(wxEVT_BUTTON, [this, id = cmd.first](wxCommandEvent&) { Focus(id); });
            sidebar->Add(b, 0, wxEXPAND | wxBOTTOM, 6);
        }
        sidebar->Add(new wxStaticText(panel, wxID_ANY, L"Llamadas y estados no disponibles en esta prueba."), 0, wxTOP, 14);
        body->Add(new wxStaticText(panel, wxID_ANY, L"Buscar chats"), 0, wxBOTTOM, 4);
        search_ = new wxTextCtrl(panel, wxID_ANY);
        search_->SetName(L"Buscar chats");
        body->Add(search_, 0, wxEXPAND | wxBOTTOM, 10);
        body->Add(new wxStaticText(panel, wxID_ANY, L"Chats"), 0, wxBOTTOM, 4);
        chats_ = new wxListBox(panel, wxID_ANY);
        chats_->SetName(L"Chats");
        body->Add(chats_, 1, wxEXPAND | wxBOTTOM, 10);
        chatTitle_ = new wxStaticText(panel, wxID_ANY, L"Conversación");
        chatTitle_->SetFont(chatTitle_->GetFont().Bold());
        body->Add(chatTitle_, 0, wxBOTTOM, 4);
        history_ = new wxListBox(panel, wxID_ANY);
        history_->SetName(L"Historial de mensajes de prueba. Menú o Mayús+F10 para opciones");
        history_->Bind(wxEVT_CONTEXT_MENU, [this](wxContextMenuEvent& event) {
            auto row = history_->GetSelection();
            if (event.GetPosition() != wxDefaultPosition) {
                row = history_->HitTest(history_->ScreenToClient(event.GetPosition()));
                if (row != wxNOT_FOUND) history_->SetSelection(row);
            }
            OpenMessageMenu(row);
        });
        history_->Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent& event) {
            if ((event.GetKeyCode() == WXK_F10 && event.ShiftDown() && !event.ControlDown() && !event.AltDown()) ||
                event.GetKeyCode() == WXK_WINDOWS_MENU) { OpenMessageMenu(history_->GetSelection()); return; }
            event.Skip();
        });
        body->Add(history_, 1, wxEXPAND | wxBOTTOM, 10);
        body->Add(new wxStaticText(panel, wxID_ANY, L"Escribir mensaje"), 0, wxBOTTOM, 4);
        compose_ = new wxTextCtrl(panel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(-1, 65), wxTE_MULTILINE);
        compose_->SetName(L"Escribir mensaje de prueba");
        body->Add(compose_, 0, wxEXPAND | wxBOTTOM, 8);
        send_ = new wxButton(panel, wxID_ANY, L"Añadir mensaje local de prueba");
        body->Add(send_, 0, wxALIGN_RIGHT);
        row->Add(sidebar, 0, wxEXPAND | wxRIGHT, 16);
        row->Add(body, 1, wxEXPAND);
        page->Add(row, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
        panel->SetSizer(page);
        auto* frameLayout = new wxBoxSizer(wxVERTICAL);
        frameLayout->Add(panel, 1, wxEXPAND);
        SetSizer(frameLayout);
        SetMinSize(wxSize(675, 530));
        for (int id : {GoProfile, GoChats, GoSearch, GoComposer, GoHistory})
            Bind(wxEVT_MENU, [this, id](wxCommandEvent&) { Focus(id); }, id);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { Hide(); }, HideWindow);
        Bind(wxEVT_ICONIZE, [this](wxIconizeEvent& event) {
            if (event.IsIconized()) CallAfter([this] { if (IsIconized()) Hide(); });
            event.Skip();
        });
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { Close(); }, wxID_EXIT);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { BeginCheck(true); }, CheckUpdates);
        Bind(wxEVT_TIMER, &MainFrame::OnUpdateTick, this);
        profiles_->Bind(wxEVT_CHOICE, [this](wxCommandEvent& e) { SwitchProfile(e.GetSelection()); });
        search_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { RefreshChats(); });
        chats_->Bind(wxEVT_LISTBOX, [this](wxCommandEvent& e) { SelectRow(e.GetSelection()); });
        chats_->Bind(wxEVT_LISTBOX_DCLICK, [this](wxCommandEvent&) { Focus(GoComposer); });
        compose_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { SaveDraft(); });
        send_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { AppendDemoMessage(); });
        SwitchProfile(0);
        Centre();
        CallAfter([this] {
            Focus(GoChats);
            if (smoke_.empty()) {
#ifndef SRS_LOOPBACK_UPDATE_TEST
                BeginCheck(false);
#endif
            }
            else RunSmoke();
        });
    }
public:
    void RestoreWindow() {
        Show();
        if (IsIconized()) Iconize(false);
        Raise();
    }
private:
    wxString root_, smoke_;
    std::unique_ptr<social::Provider> provider_ = std::make_unique<social::DemoProvider>();
    social::Drafts drafts_;
    std::vector<social::Id> profileIds_, chatIds_;
    social::Id profile_ = 0, chat_ = 0;
    wxChoice* profiles_{};
    wxListBox *chats_{}, *history_{};
    wxTextCtrl *search_{}, *compose_{};
    wxStaticText* chatTitle_{};
    wxButton* send_{};
    std::vector<social::Message> displayed_;

    void SaveDraft() { drafts_.Save(profile_, chat_, compose_->GetValue().ToStdWstring()); }
    void SwitchProfile(int row) {
        if (row < 0 || static_cast<size_t>(row) >= profileIds_.size()) return;
        SaveDraft();
        profile_ = profileIds_[row];
        chat_ = 0;
        profiles_->SetSelection(row);
        SetTitle(L"Servicios de Radio Social | Prueba local | " + profiles_->GetString(row));
        search_->ChangeValue(wxEmptyString);
        RefreshChats();
    }
    void RefreshChats() {
        SaveDraft();
        const auto query = search_->GetValue().Lower().Trim().Trim(false);
        const auto items = provider_->Chats(profile_);
        int selection = wxNOT_FOUND;
        chats_->Freeze(); chats_->Clear(); chatIds_.clear();
        for (const auto& item : items) {
            const wxString label(item.label);
            if (!query.empty() && !label.Lower().Contains(query)) continue;
            if (item.id == chat_) selection = static_cast<int>(chatIds_.size());
            chats_->Append(label); chatIds_.push_back(item.id);
        }
        if (selection == wxNOT_FOUND && !chatIds_.empty()) selection = 0;
        chats_->SetSelection(selection);
        chats_->Thaw();
        SelectRow(selection);
    }
    void SelectRow(int row) {
        SaveDraft();
        chat_ = row < 0 || static_cast<size_t>(row) >= chatIds_.size() ? 0 : chatIds_[row];
        RenderChat();
    }
    void RenderChat() {
        history_->Clear(); displayed_.clear();
        wxString title = L"Ningún chat seleccionado";
        for (const auto& item : provider_->Chats(profile_)) {
            if (item.id != chat_) continue;
            title = wxString(item.label);
            displayed_ = item.messages;
            for (const auto& message : displayed_) history_->Append(wxString(message.label));
            break;
        }
        if (!displayed_.empty()) history_->SetSelection(0);
        chatTitle_->SetLabel(title);
        compose_->Enable(chat_ != 0); send_->Enable(chat_ != 0);
        compose_->SetName(chat_ ? L"Escribir mensaje de prueba para " + title : wxString(L"Escribir mensaje de prueba"));
        compose_->ChangeValue(wxString(drafts_.Load(profile_, chat_)));
        Layout();
    }
    static wxString ActionLabel(social::Action action) {
        using A = social::Action;
        switch (action) {
            case A::Reply: return L"Responder";
            case A::PrivateReply: return L"Responder en privado";
            case A::React: return L"Reaccionar…";
            case A::RemoveReaction: return L"Quitar reacción";
            case A::Forward: return L"Reenviar…";
            case A::Copy: return L"Copiar texto";
            case A::CopyLink: return L"Copiar enlace";
            case A::Star: return L"Destacar";
            case A::Unstar: return L"Quitar destacado";
            case A::Pin: return L"Fijar…";
            case A::Unpin: return L"Desfijar";
            case A::Edit: return L"Editar…";
            case A::Info: return L"Info del mensaje";
            case A::Play: return L"Reproducir nota de voz";
            case A::Open: return L"Abrir adjunto";
            case A::Save: return L"Guardar adjunto…";
            case A::DeleteLocal: return L"Eliminar para mí…";
            case A::DeleteEveryone: return L"Eliminar para todos…";
            case A::Report: return L"Reportar…";
            case A::Select: return L"Seleccionar mensaje";
        }
        return wxEmptyString;
    }
    void OpenMessageMenu(int row) {
        if (row < 0 || static_cast<size_t>(row) >= displayed_.size()) return;
        const auto actions = social::MessageActions(displayed_[row]);
        wxMenu menu;
        int id = wxID_HIGHEST + 100;
        for (auto action : actions) {
            menu.Append(id, ActionLabel(action));
            menu.Bind(wxEVT_MENU, [this, action](wxCommandEvent&) {
                const auto label = ActionLabel(action);
                SetStatusText(L"Demostración: " + label + L". No se ha realizado ninguna acción real.");
                wxMessageBox(label + L" es una opción de demostración. No se ha realizado ninguna acción real.",
                             L"Menú de mensaje de prueba", wxOK | wxICON_INFORMATION, this);
            }, id++);
        }
        history_->PopupMenu(&menu);
        history_->SetFocus();
    }
    void AppendDemoMessage() {
        auto value = compose_->GetValue().Trim().Trim(false);
        if (!provider_->AppendLocalExample(profile_, chat_, value.ToStdWstring())) return;
        drafts_.Save(profile_, chat_, L"");
        RenderChat();
        SetStatusText(L"Mensaje de prueba añadido. No se ha enviado nada.");
        Focus(GoComposer);
    }
    void Focus(int id) {
        wxWindow* target = nullptr;
        switch (id) {
            case GoProfile: target = profiles_; break;
            case GoChats: target = chats_; break;
            case GoSearch: target = search_; break;
            case GoHistory: target = history_; break;
            default: target = compose_; break;
        }
        if (target->IsEnabled()) target->SetFocus();
        else {
            SetStatusText(L"No hay un chat seleccionado.");
            chats_->SetFocus();
        }
    }
    void RunSmoke() {
        bool ok = true;
        for (auto [id, widget] : std::vector<std::pair<int, wxWindow*>>{{GoChats, chats_}, {GoSearch, search_},
               {GoComposer, compose_}, {GoHistory, history_}, {GoProfile, profiles_}}) {
            wxCommandEvent event(wxEVT_MENU, id);
            ProcessWindowEvent(event);
            ok = ok && wxWindow::FindFocus() == widget;
        }
        compose_->ChangeValue(L"draft from Personal");
        SwitchProfile(1);
        ok = ok && compose_->GetValue().empty() && history_->GetCount() == 1;
        compose_->ChangeValue(L"draft from Radio");
        SwitchProfile(0);
        ok = ok && compose_->GetValue() == L"draft from Personal";
        SwitchProfile(1);
        ok = ok && compose_->GetValue() == L"draft from Radio";
        search_->ChangeValue(L"no-match"); RefreshChats();
        ok = ok && !compose_->IsEnabled() && chats_->GetCount() == 0;
        SwitchProfile(0); compose_->ChangeValue(wxEmptyString); SaveDraft(); Focus(GoChats);
        wxCommandEvent hide(wxEVT_MENU, HideWindow);
        ProcessWindowEvent(hide);
        ok = ok && !IsShown();
        RestoreWindow();
        ok = ok && IsShown() && !IsIconized();
        std::ofstream out{std::filesystem::path(smoke_.ToStdWstring())};
        out << (ok ? "ok-native-focus-and-profiles" : "error-native-smoke") << '\n';
    }
    wxTimer updateTimer_;
    std::future<social::Update> checking_;
    std::future<bool> downloading_;
    std::filesystem::path installer_;
    bool showCheckResult_ = false;

    void BeginCheck(bool manual) {
        if (downloading_.valid()) return;
        showCheckResult_ = showCheckResult_ || manual;
        if (checking_.valid()) return;
        if (manual) SetStatusText(L"Buscando actualizaciones…");
        try { checking_ = std::async(std::launch::async, [] { return social::CheckUpdate(); }); }
        catch (const std::exception&) { if (manual) SetStatusText(L"No se pudo iniciar la comprobación."); return; }
        updateTimer_.Start(250);
    }
    void OnUpdateTick(wxTimerEvent&) {
        using social::Update;
        if (checking_.valid()) {
            if (checking_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
            updateTimer_.Stop();
            Update found;
            try { found = checking_.get(); } catch (const std::exception&) {}
            const bool manual = showCheckResult_;
            showCheckResult_ = false;
            if (found.status != Update::Status::Available) {
                if (!manual) return;
                const wxString message = found.status == Update::Status::Error ? L"No se pudo comprobar la actualización de forma segura." :
                    found.status == Update::Status::NoRelease ? L"No hay una versión pública disponible todavía." : L"Ya tienes la última versión.";
                SetStatusText(message);
                wxMessageBox(message, L"Actualizaciones", wxOK | wxICON_INFORMATION, this);
                return;
            }
            const auto version = wxString::FromUTF8(found.tag.c_str());
            wxDialog dialog(this, wxID_ANY, L"Actualización de Servicios de Radio Social");
            auto* layout = new wxBoxSizer(wxVERTICAL);
            auto* text = new wxStaticText(&dialog, wxID_ANY,
                L"Está disponible " + version + L". ¿Descargar e instalar ahora?\nSe cerrará la aplicación. Guarda antes cualquier borrador de prueba.");
            layout->Add(text, 0, wxALL, 12);
            auto* buttons = new wxBoxSizer(wxHORIZONTAL);
            auto* install = new wxButton(&dialog, wxID_ANY, L"&Instalar actualización");
            auto* cancel = new wxButton(&dialog, wxID_CANCEL, L"Ahora no");
            buttons->Add(install, 0, wxRIGHT, 8);
            buttons->Add(cancel);
            layout->Add(buttons, 0, wxALIGN_RIGHT | wxLEFT | wxRIGHT | wxBOTTOM, 12);
            dialog.SetSizerAndFit(layout);
            install->Bind(wxEVT_BUTTON, [&dialog](wxCommandEvent&) { dialog.EndModal(wxID_YES); });
            cancel->SetDefault();
            dialog.CallAfter([cancel] { cancel->SetFocus(); });
            if (dialog.ShowModal() != wxID_YES) return;
            dialog.Hide();
            const auto dir = root_ + L"\\Actualizaciones";
            if (!wxFileName::DirExists(dir) && !wxFileName::Mkdir(dir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL)) {
                wxMessageBox(L"No se pudo preparar la carpeta de descarga.", L"Actualizaciones", wxOK | wxICON_ERROR, this);
                return;
            }
            auto uniquePath = wxFileName::CreateTempFileName(dir + L"\\SRS-");
            if (uniquePath.empty()) {
                wxMessageBox(L"No se pudo preparar el archivo de descarga.", L"Actualizaciones", wxOK | wxICON_ERROR, this);
                return;
            }
            wxRemoveFile(uniquePath);
            installer_ = std::filesystem::path((uniquePath + L".exe").ToStdWstring());
            try {
                downloading_ = std::async(std::launch::async, [found, file = installer_] {
                    return social::DownloadUpdate(found, file);
                });
            } catch (const std::exception&) {
                wxMessageBox(L"No se pudo iniciar la descarga.", L"Actualizaciones", wxOK | wxICON_ERROR, this);
                return;
            }
            SetStatusText(L"Descargando y verificando el instalador…");
            updateTimer_.Start(250);
            return;
        }
        if (!downloading_.valid() || downloading_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        updateTimer_.Stop();
        bool valid = false;
        try { valid = downloading_.get(); } catch (const std::exception&) {}
        if (!valid) {
            std::error_code ec;
            std::filesystem::remove(installer_, ec);
            SetStatusText(L"No se pudo verificar el instalador.");
            wxMessageBox(L"No se pudo descargar o verificar el instalador. No se ejecutó nada.", L"Actualizaciones", wxOK | wxICON_ERROR, this);
            return;
        }
#ifdef SRS_LOOPBACK_UPDATE_TEST
        // Only the separate CI test executable; the shipped app always opens the normal installer wizard.
        const wchar_t* args = L"/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP-";
#else
        const wchar_t* args = nullptr;
#endif
        const auto result = reinterpret_cast<INT_PTR>(ShellExecuteW(static_cast<HWND>(GetHandle()), L"open", installer_.c_str(), args, nullptr, SW_SHOWNORMAL));
        if (result <= 32) {
            wxMessageBox(L"Windows no inició el instalador. No se aplicó la actualización.", L"Actualizaciones", wxOK | wxICON_WARNING, this);
            return;
        }
        Close();
    }


};
class SocialApp final : public wxApp {
    wxString smoke_;
    std::unique_ptr<wxSingleInstanceChecker> guard_;
    HANDLE reopen_ = nullptr;
    wxTimer reopenTimer_;
public:
    SocialApp() : reopenTimer_(this) {}
    ~SocialApp() override { if (reopen_) CloseHandle(reopen_); }
private:
    void OnInitCmdLine(wxCmdLineParser& parser) override {
        wxApp::OnInitCmdLine(parser);
        parser.AddOption(wxEmptyString, "smoke-result", "Write the Windows native UI smoke-test outcome");
    }
    bool OnCmdLineParsed(wxCmdLineParser& parser) override {
        parser.Found("smoke-result", &smoke_);
        return wxApp::OnCmdLineParsed(parser);
    }
    bool OnInit() override {
        if (!wxApp::OnInit()) return false;
        SetAppName("ServiciosRadioSocial");
        if (smoke_.empty()) {
            const wxString instance = "ServiciosRadioSocial-" + wxGetUserId();
            const auto eventName = (L"Local\\ServiciosRadioSocial-Reopen-" + wxGetUserId()).ToStdWstring();
            reopen_ = CreateEventW(nullptr, FALSE, FALSE, eventName.c_str());
            guard_ = std::make_unique<wxSingleInstanceChecker>(instance);
            if (guard_->IsAnotherRunning()) {
                if (reopen_) SetEvent(reopen_);
                else wxMessageBox(L"La aplicación ya está abierta, pero Windows no pudo volver a mostrarla.",
                                  L"Servicios de Radio Social", wxOK | wxICON_INFORMATION);
                // Skip the normal wxApp error path for a successful reopen.
                CallAfter([this] { ExitMainLoop(); });
                return true;
            }
            if (!reopen_) {
                wxMessageBox(L"Windows no pudo preparar la reapertura de la ventana.", L"Servicios de Radio Social", wxOK | wxICON_ERROR);
                return false;
            }
        }
        auto* frame = new MainFrame(wxStandardPaths::Get().GetUserLocalDataDir(), smoke_);
        SetTopWindow(frame); frame->Show();
        if (reopen_) {
            Bind(wxEVT_TIMER, [this, frame](wxTimerEvent&) {
                if (WaitForSingleObject(reopen_, 0) == WAIT_OBJECT_0) frame->RestoreWindow();
            }, reopenTimer_.GetId());
            reopenTimer_.Start(200);
        }
        return true;
    }
    int OnExit() override { reopenTimer_.Stop(); return wxApp::OnExit(); }
};
}
wxIMPLEMENT_APP(SocialApp);
