#include <wx/wx.h>
#include <wx/cmdline.h>
#include <wx/filename.h>
#include <wx/fileconf.h>
#include <wx/choicdlg.h>
#include <wx/textdlg.h>
#include <wx/snglinst.h>
#include <wx/utils.h>
#include <wx/timer.h>
#include <memory>
#include <chrono>
#include <future>
#include <system_error>
#include <windows.h>
#include <shellapi.h>
#include "updater.h"
#include <wx/stdpaths.h>
#include <wx/webview.h>
#include <WebView2.h>
#include <wrl.h>
#include <fstream>
#include <filesystem>
#include "origin.h"

using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Callback;

namespace {
constexpr auto Home = L"https://web.whatsapp.com/";
constexpr auto Blank = L"about:blank";
constexpr int Focus = wxID_HIGHEST + 10, OpenBrowser = Focus + 1, AddProfile = Focus + 2, ChooseProfile = Focus + 3, CheckUpdates = Focus + 4;

class NetworkPanel : public wxPanel {
public:
    explicit NetworkPanel(wxWindow* parent) : wxPanel(parent) {}
    virtual void ReloadContent() = 0;
    virtual void FocusContent() = 0;
};

class WhatsAppPanel final : public NetworkPanel {
public:
    WhatsAppPanel(wxFrame* frame, const wxString& profileDir, const wxString& profileName, const wxString& result)
        : NetworkPanel(frame), frame_(frame), testResult_(result) {
        auto* sizer = new wxBoxSizer(wxVERTICAL);
        auto* heading = new wxStaticText(this, wxID_ANY, L"WhatsApp | Perfil: " + profileName);
        heading->SetFont(heading->GetFont().Bold());
        sizer->Add(heading, 0, wxLEFT | wxRIGHT | wxTOP, 12);
        button_ = new wxButton(this, Focus, L"&Ir a WhatsApp");
        button_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { FocusContent(); });
        button_->Disable();
        sizer->Add(button_, 0, wxALL, 12);
        SetSizer(sizer);
        frame_->SetStatusText(L"Iniciando WhatsApp Web…");

        if (!wxWebView::IsBackendAvailable(wxWebViewBackendEdge)) {
            SetFailure(sizer, L"Falta Microsoft Edge WebView2 Runtime. Instálalo y vuelve a abrir la aplicación.", "runtime-missing");
            return;
        }
        if (!wxFileName::DirExists(profileDir) && !wxFileName::Mkdir(profileDir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL)) {
            SetFailure(sizer, L"No se pudo crear la carpeta local del perfil de WhatsApp.", "profile-directory");
            return;
        }
        auto config = wxWebView::NewConfiguration(wxWebViewBackendEdge);
        config.SetDataPath(profileDir);
        view_ = wxWebView::New(config);
        if (!view_) {
            SetFailure(sizer, L"No se pudo iniciar el componente de WhatsApp Web.", "backend-allocation");
            return;
        }
        view_->Bind(wxEVT_WEBVIEW_CREATED, &WhatsAppPanel::OnCreated, this);
        view_->Bind(wxEVT_WEBVIEW_NAVIGATING, &WhatsAppPanel::OnNavigating, this);
        view_->Bind(wxEVT_WEBVIEW_NEWWINDOW, [this](wxWebViewEvent& event) {
            event.Veto();
            if (event.GetNavigationAction() == wxWEBVIEW_NAV_ACTION_USER && IsWhatsAppUrl(event.GetURL().ToStdWstring())) {
                const auto url = event.GetURL();
                CallAfter([this, url] { if (view_) view_->LoadURL(url); });
            }
        });
        view_->Bind(wxEVT_WEBVIEW_LOADED, &WhatsAppPanel::OnLoaded, this);
        view_->Bind(wxEVT_WEBVIEW_ERROR, &WhatsAppPanel::OnLoadError, this);
        if (!view_->Create(this, wxID_ANY, Blank)) {
            delete view_;
            view_ = nullptr;
            SetFailure(sizer, L"No se pudo abrir WhatsApp Web.", "backend-create");
            return;
        }
        view_->SetName(L"Contenido de WhatsApp Web");
        view_->EnableAccessToDevTools(false);
        sizer->Add(view_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
        button_->Enable();
        CallAfter([this] { if (wxWindow::FindFocus() == nullptr) button_->SetFocus(); });
    }
    ~WhatsAppPanel() override {
        if (core_ && permissionRegistered_) core_->remove_PermissionRequested(permissionToken_);
    }
    void ReloadContent() override {
        if (!view_ || !core_) return;
        frame_->SetStatusText(L"Recargando WhatsApp Web…");
        view_->LoadURL(Home);
    }
    void FocusContent() override {
        if (view_ && core_) view_->SetFocus();
    }
private:
    wxFrame* frame_;
    wxString testResult_;
    wxWebView* view_ = nullptr;
    wxButton* button_ = nullptr;
    ComPtr<ICoreWebView2> core_;
    EventRegistrationToken permissionToken_{};
    bool permissionRegistered_ = false;
    bool smokeDone_ = false;

    void Smoke(const char* result) {
        if (testResult_.empty() || smokeDone_) return;
        std::ofstream output{std::filesystem::path(testResult_.ToStdWstring())};
        output << result << '\n';
        output.close();
        smokeDone_ = true;
    }
    void SetFailure(wxSizer* sizer, const wxString& text, const char* result) {
        frame_->SetStatusText(text);
        sizer->Add(new wxStaticText(this, wxID_ANY, text), 0, wxALL, 12);
        Smoke(result);
    }
    void OnCreated(wxWebViewEvent&) {
        // The wxWidgets 3.4 Edge backend returns ICoreWebView2_2*.
        auto* native = static_cast<ICoreWebView2_2*>(view_->GetNativeBackend());
        if (!native || FAILED(native->QueryInterface(IID_PPV_ARGS(&core_)))) {
            frame_->SetStatusText(L"No se pudo conectar con el componente de WhatsApp Web.");
            Smoke("backend-native");
            return;
        }
        auto handler = Callback<ICoreWebView2PermissionRequestedEventHandler>(
            [this](ICoreWebView2*, ICoreWebView2PermissionRequestedEventArgs* args) -> HRESULT {
                return OnPermission(args);
            });
        permissionRegistered_ = SUCCEEDED(core_->add_PermissionRequested(handler.Get(), &permissionToken_));
        if (!permissionRegistered_) {
            frame_->SetStatusText(L"No se pudieron configurar los permisos de llamadas.");
            Smoke("permission-hook");
            return;
        }
        // wxWidgets finishes registering its navigation events after CREATED.
        CallAfter([this] {
            ComPtr<ICoreWebView2Settings> settings;
            if (SUCCEEDED(core_->get_Settings(&settings)) && settings) {
                settings->put_IsWebMessageEnabled(FALSE);
                ComPtr<ICoreWebView2Settings8> settings8;
                if (SUCCEEDED(settings.As(&settings8))) settings8->put_IsReputationCheckingRequired(TRUE);
            }
            view_->LoadURL(Home);
        });
    }
    HRESULT OnPermission(ICoreWebView2PermissionRequestedEventArgs* args) {
        COREWEBVIEW2_PERMISSION_KIND kind{};
        LPWSTR uri = nullptr;
        args->get_PermissionKind(&kind);
        args->get_Uri(&uri);
        const bool trusted = uri && IsWhatsAppUrl(uri) && IsWhatsAppUrl(view_->GetCurrentURL().ToStdWstring());
        CoTaskMemFree(uri);
        ComPtr<ICoreWebView2PermissionRequestedEventArgs3> args3;
        const bool temporary = SUCCEEDED(args->QueryInterface(IID_PPV_ARGS(&args3))) &&
                               SUCCEEDED(args3->put_SavesInProfile(FALSE));
        if (!trusted) return args->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY);
        if (kind != COREWEBVIEW2_PERMISSION_KIND_MICROPHONE && kind != COREWEBVIEW2_PERMISSION_KIND_CAMERA)
            return args->put_State(COREWEBVIEW2_PERMISSION_STATE_DEFAULT);
        if (!temporary) return args->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY);
        ComPtr<ICoreWebView2Deferral> deferral;
        if (FAILED(args->GetDeferral(&deferral)) || !deferral)
            return args->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY);
        ComPtr<ICoreWebView2PermissionRequestedEventArgs> request(args);
        // Keep media off until the user agrees.
        CallAfter([this, kind, request, deferral] {
            const bool mic = kind == COREWEBVIEW2_PERMISSION_KIND_MICROPHONE;
            int answer = wxNO;
            if (view_ && IsWhatsAppUrl(view_->GetCurrentURL().ToStdWstring())) {
                wxMessageDialog dialog(this,
                    mic ? L"WhatsApp Web quiere usar el micrófono. ¿Permitir esta solicitud?"
                        : L"WhatsApp Web quiere usar la cámara. ¿Permitir esta solicitud?",
                    L"Permiso de WhatsApp Web", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION);
                answer = dialog.ShowModal();
            }
            request->put_State(answer == wxID_YES ? COREWEBVIEW2_PERMISSION_STATE_ALLOW
                                                  : COREWEBVIEW2_PERMISSION_STATE_DENY);
            deferral->Complete();
        });
        return S_OK;
    }
    void OnNavigating(wxWebViewEvent& event) {
        if (!event.IsTargetMainFrame()) return;
        if (event.GetURL() == Blank || IsWhatsAppUrl(event.GetURL().ToStdWstring())) return;
        event.Veto();
        frame_->SetStatusText(L"Enlace externo no abierto en el perfil de WhatsApp.");
    }
    void OnLoaded(wxWebViewEvent& event) {
        if (!IsWhatsAppUrl(event.GetURL().ToStdWstring())) return;
        frame_->SetStatusText(L"WhatsApp Web cargado. Usa Ir a WhatsApp para entrar al contenido.");
        if (permissionRegistered_) Smoke("ok-whatsapp-origin");
    }
    void OnLoadError(wxWebViewEvent& event) {
        if (event.GetURL() == Blank) return;
        frame_->SetStatusText(L"WhatsApp Web no pudo cargar. Usa Red, Recargar WhatsApp.");
        Smoke("page-load-error");
    }
};

class MainFrame final : public wxFrame {
public:
    MainFrame(const wxString& root, const wxString& result)
        : wxFrame(nullptr, wxID_ANY, L"Servicios de Radio Social", wxDefaultPosition, wxSize(1040, 730)),
          root_(root), result_(result), updateTimer_(this) {
        CreateStatusBar();
        auto* actions = new wxMenu;
        actions->Append(Focus, L"&Ir a WhatsApp\tF6");
        actions->Append(wxID_REFRESH, L"&Recargar WhatsApp\tF5");
        actions->Append(OpenBrowser, L"Abrir WhatsApp Web en el &navegador");
        actions->AppendSeparator();
        actions->Append(wxID_EXIT, L"&Salir");
        auto* profiles = new wxMenu;
        profiles->Append(AddProfile, L"&Añadir cuenta de WhatsApp…");
        profiles->Append(ChooseProfile, L"&Cambiar de cuenta…");
        auto* menuBar = new wxMenuBar;
        menuBar->Append(actions, L"&Red");
        if (result_.empty()) menuBar->Append(profiles, L"&Cuentas");
        else delete profiles;
        if (result_.empty()) {
            auto* help = new wxMenu;
            help->Append(CheckUpdates, L"&Buscar actualizaciones…\tCtrl-Alt-U");
            menuBar->Append(help, L"A&yuda");
        }
        SetMenuBar(menuBar);
        layout_ = new wxBoxSizer(wxVERTICAL);
        SetSizer(layout_);
        names_.Add(L"Principal");
        long selected = 0;
        if (result_.empty()) {
            config_ = std::make_unique<wxFileConfig>("ServiciosRadioSocial", wxEmptyString,
                root_ + L"\\perfiles.ini", wxEmptyString, wxCONFIG_USE_LOCAL_FILE);
            for (long id = 1; id < 1000; ++id) {
                wxString name;
                if (!config_->Read(ProfileKey(id), &name) || name.empty()) break;
                names_.Add(name);
            }
            config_->Read("Seleccionado", &selected, 0L);
            if (selected < 0 || static_cast<size_t>(selected) >= names_.size()) selected = 0;
        }
        ShowProfile(static_cast<size_t>(selected));
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { panel_->FocusContent(); }, Focus);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { panel_->ReloadContent(); }, wxID_REFRESH);
        Bind(wxEVT_MENU, [](wxCommandEvent&) { wxLaunchDefaultBrowser(Home); }, OpenBrowser);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { Close(); }, wxID_EXIT);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { AddAccount(); }, AddProfile);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) {
            wxSingleChoiceDialog dialog(this, L"Elige la cuenta que quieres usar.", L"Cambiar de cuenta de WhatsApp", names_);
            dialog.SetSelection(static_cast<int>(active_));
            if (dialog.ShowModal() == wxID_OK && dialog.GetSelection() >= 0 &&
                static_cast<size_t>(dialog.GetSelection()) != active_)
                ShowProfile(static_cast<size_t>(dialog.GetSelection()));
        }, ChooseProfile);
        if (result_.empty()) {
            Bind(wxEVT_MENU, [this](wxCommandEvent&) { BeginCheck(true); }, CheckUpdates);
            Bind(wxEVT_TIMER, &MainFrame::OnUpdateTick, this);
            CallAfter([this] { BeginCheck(false); });
        }
        Centre();
    }
private:
    wxString root_, result_;
    wxArrayString names_;
    std::unique_ptr<wxFileConfig> config_;
    wxBoxSizer* layout_ = nullptr;
    NetworkPanel* panel_ = nullptr;
    size_t active_ = 0;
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
            if (wxMessageBox(L"Está disponible " + version + L". ¿Descargar e instalar ahora? Se cerrará la aplicación. No actualices durante una llamada.",
                             L"Actualización de Servicios de Radio Social", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) return;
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
        const auto result = reinterpret_cast<INT_PTR>(ShellExecuteW(static_cast<HWND>(GetHandle()), L"open", installer_.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
        if (result <= 32) {
            wxMessageBox(L"Windows no inició el instalador. No se aplicó la actualización.", L"Actualizaciones", wxOK | wxICON_WARNING, this);
            return;
        }
        Close();
    }


    static wxString ProfileKey(long id) { return wxString::Format("Cuenta%ld", id); }
    void ShowProfile(size_t index) {
        if (panel_) {
            layout_->Detach(panel_);
            panel_->Hide();
            panel_->Destroy();
        }
        active_ = index;
        auto dir = result_.empty() ? root_ + wxString::Format(L"\\Perfiles\\WhatsApp-%lu", static_cast<unsigned long>(index))
                                   : result_ + L".webview";
        // Store sessions by network and ID, not by name or telephone number.
        panel_ = new WhatsAppPanel(this, dir, names_[index], result_);
        layout_->Add(panel_, 1, wxEXPAND);
        SetTitle(L"Servicios de Radio Social | WhatsApp | " + names_[index]);
        Layout();
        if (config_) { config_->Write("Seleccionado", static_cast<long>(index)); config_->Flush(); }
    }
    void AddAccount() {
        if (!config_ || names_.size() >= 1000) return;
        wxTextEntryDialog dialog(this, L"Ponle un nombre para identificarla, por ejemplo, Radio.", L"Añadir cuenta de WhatsApp");
        if (dialog.ShowModal() != wxID_OK) return;
        wxString name = dialog.GetValue().Trim().Trim(false);
        if (name.empty() || name.size() > 60 || names_.Index(name, false) != wxNOT_FOUND) {
            wxMessageBox(L"Escribe un nombre distinto, de entre 1 y 60 caracteres.", L"Nombre de cuenta", wxOK | wxICON_INFORMATION, this);
            return;
        }
        const auto index = names_.size();
        if (!config_->Write(ProfileKey(static_cast<long>(index)), name) || !config_->Flush()) {
            wxMessageBox(L"No se pudo guardar la nueva cuenta.", L"Cuentas", wxOK | wxICON_ERROR, this);
            return;
        }
        names_.Add(name);
        ShowProfile(index);
    }
};

class SocialApp final : public wxApp {
    wxString testResult_;
    std::unique_ptr<wxSingleInstanceChecker> singleInstance_;
    void OnInitCmdLine(wxCmdLineParser& parser) override {
        wxApp::OnInitCmdLine(parser);
        parser.AddOption(wxEmptyString, "smoke-result", "Write the Windows CI smoke-test outcome");
    }
    bool OnCmdLineParsed(wxCmdLineParser& parser) override {
        parser.Found("smoke-result", &testResult_);
        return wxApp::OnCmdLineParsed(parser);
    }
    bool OnInit() override {
        if (!wxApp::OnInit()) return false;
        SetAppName("ServiciosRadioSocial");
        const auto root = wxStandardPaths::Get().GetUserLocalDataDir();
        if (testResult_.empty()) {
            singleInstance_ = std::make_unique<wxSingleInstanceChecker>("ServiciosRadioSocial-" + wxGetUserId());
            if (singleInstance_->IsAnotherRunning()) {
                wxMessageBox(L"Ya hay una ventana de Servicios de Radio Social abierta.", L"Servicios de Radio Social", wxOK | wxICON_INFORMATION);
                return false;
            }
            if (!wxFileName::DirExists(root) && !wxFileName::Mkdir(root, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL)) {
                wxMessageBox(L"No se pudo crear la carpeta local de la aplicación.", L"Servicios de Radio Social", wxOK | wxICON_ERROR);
                return false;
            }
        }
        auto* frame = new MainFrame(root, testResult_);
        SetTopWindow(frame);
        frame->Show();
        return true;
    }
};
}
wxIMPLEMENT_APP(SocialApp);
