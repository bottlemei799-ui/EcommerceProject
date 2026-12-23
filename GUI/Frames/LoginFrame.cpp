#include "GUI/Frames/LoginFrame.h"
#include "GUI/Frames/BuyerFrame.h"
#include <string>

namespace
{
    // 示範用格式檢查，不驗證信箱或電話是否存在。
    bool ValidEmail(const std::wstring& text)
    {
        const auto at = text.find(L'@');
        const auto dot = text.rfind(L'.');
        return at != std::wstring::npos && at > 0 && at == text.rfind(L'@')
            && dot != std::wstring::npos && dot > at + 1 && dot + 1 < text.size()
            && text.front() != L'.' && text[at - 1] != L'.' && text[at + 1] != L'.'
            && text.find(L"..") == std::wstring::npos
            && text.find_first_of(L" \t\r\n") == std::wstring::npos;
    }

    bool ValidPhone(const std::wstring& text)
    {
        const size_t start = !text.empty() && text.front() == L'+' ? 1 : 0;
        const size_t count = text.size() - start;
        return count >= 8 && count <= 15
            && text.find_first_not_of(L"0123456789", start) == std::wstring::npos;
    }

    bool ValidDemoAccount(bool facebook, const std::wstring& account)
    {
        return ValidEmail(account) || (facebook && ValidPhone(account));
    }

    bool ValidDemoPassword(const std::wstring& text)
    {
        return text.find_first_not_of(L" \t\r\n\u3000") != std::wstring::npos;
    }

    // 本機操作示範。僅在此工作階段顯示帳號格式，密碼不離開表單。
    bool DemoForm(wxWindow* parent, bool facebook, std::string& shown)
    {
        wxDialog dialog(parent, wxID_ANY, facebook ? L"FB 登入" : L"Google 登入");
        const int gap = dialog.FromDIP(12);
        auto* form = new wxBoxSizer(wxVERTICAL);
        auto* heading = new wxStaticText(&dialog, wxID_ANY,
            facebook ? L"FB 登入" : L"Google 登入");
        heading->SetFont(wxFont(wxFontInfo(15).Bold()));
        heading->SetForegroundColour(wxColour(19,88,71));
        form->Add(heading, 0, wxBOTTOM, gap);
        form->Add(new wxStaticText(&dialog, wxID_ANY, L"僅檢查格式，未連接第三方服務。請使用虛構資料。"), 0, wxBOTTOM, gap);
        
        form->Add(new wxStaticText(&dialog, wxID_ANY,
            facebook ? L"帳號（電子郵件或電話）" : L"帳號（電子郵件）"), 0, wxBOTTOM, gap/2);
        const auto size = dialog.FromDIP(wxSize(330,34));
        auto* account = new wxTextCtrl(&dialog, wxID_ANY, wxEmptyString, wxDefaultPosition, size);
       
        form->Add(account, 0, wxEXPAND | wxBOTTOM, gap);
        form->Add(new wxStaticText(&dialog, wxID_ANY, L"測試密碼（請勿輸入真實密碼）"), 0, wxBOTTOM, gap/2);
        auto* password = new wxTextCtrl(&dialog, wxID_ANY, wxEmptyString, wxDefaultPosition, size, wxTE_PASSWORD);
        form->Add(password, 0, wxEXPAND | wxBOTTOM, gap);
        auto* actions = new wxBoxSizer(wxHORIZONTAL);
        auto* cancel = new wxButton(&dialog, wxID_CANCEL, L"取消");
        auto* enter = new wxButton(&dialog, wxID_ANY, L"登入");
        actions->Add(cancel, 1, wxRIGHT, gap);
        actions->Add(enter, 1);
        form->Add(actions, 0, wxEXPAND);
        auto* outer = new wxBoxSizer(wxVERTICAL);
        outer->Add(form, 1, wxEXPAND | wxALL, 2*gap);
        dialog.SetSizerAndFit(outer);
        dialog.CentreOnParent();
        enter->SetDefault();
        enter->Bind(wxEVT_BUTTON, [&dialog, account, password, facebook](wxCommandEvent&) {
            auto value = account->GetValue();
            value.Trim(true).Trim(false);
            if (!ValidDemoAccount(facebook, value.ToStdWstring()))
            {
                wxMessageBox(facebook ? L"請輸入電子郵件或 8 至 15 位電話號碼，可加國際冠碼 +。"
                                      : L"請輸入電子郵件格式，例如 reader@example.com。",
                             L"請確認帳號格式", wxOK | wxICON_INFORMATION, &dialog);
                account->SetFocus();
                return;
            }
            if (!ValidDemoPassword(password->GetValue().ToStdWstring()))
            {
                wxMessageBox(L"請填寫測試密碼，不可只有空白。", L"請確認測試密碼",
                             wxOK | wxICON_INFORMATION, &dialog);
                password->SetFocus();
                return;
            }
            dialog.EndModal(wxID_OK);
        });
        account->SetFocus();
        const bool accepted = dialog.ShowModal() == wxID_OK;
        if (accepted) {
            auto value = account->GetValue();
            shown = value.Trim(true).Trim(false).ToStdString(wxConvUTF8);
        }
        account->Clear();
        password->Clear();
        return accepted;
    }
}


LoginFrame::LoginFrame()
    : wxFrame(nullptr, wxID_ANY, L"線上書局")
{
    auto* panel = new wxPanel(this);
    auto* form = new wxBoxSizer(wxVERTICAL);
    const int gap = FromDIP(10);
    const int margin = FromDIP(22);
    const wxSize fieldSize(FromDIP(340), FromDIP(36));

    auto* title = new wxStaticText(panel, wxID_ANY, L"會員登入");
    title->SetFont(wxFont(wxFontInfo(17).Bold()));
    title->SetForegroundColour(wxColour(19, 88, 71));
    form->Add(title, 0, wxBOTTOM, 2 * gap);

    form->Add(new wxStaticText(panel, wxID_ANY, L"帳號"), 0, wxBOTTOM, gap / 2);
    usernameInput = new wxTextCtrl(panel, wxID_ANY, wxEmptyString,
                                   wxDefaultPosition, fieldSize);
    form->Add(usernameInput, 0, wxEXPAND | wxBOTTOM, gap);

    form->Add(new wxStaticText(panel, wxID_ANY, L"密碼"), 0, wxBOTTOM, gap / 2);
    passwordInput = new wxTextCtrl(panel, wxID_ANY, wxEmptyString,
                                   wxDefaultPosition, fieldSize, wxTE_PASSWORD);
    form->Add(passwordInput, 0, wxEXPAND | wxBOTTOM, gap);

    const wxString roles[] = { L"買家", L"賣家" };
    roleInput = new wxRadioBox(panel, wxID_ANY, L"登入身分", wxDefaultPosition,
                               wxDefaultSize, 2, roles, 2, wxRA_SPECIFY_COLS);
    roleInput->SetSelection(0);
    form->Add(roleInput, 0, wxEXPAND | wxBOTTOM, 2 * gap);

    auto* login = new wxButton(panel, wxID_ANY, L"登入", wxDefaultPosition,
                               wxSize(-1, FromDIP(42)));
    login->SetDefault();
    form->Add(login, 0, wxEXPAND | wxBOTTOM, gap);

    auto* actions = new wxBoxSizer(wxHORIZONTAL);
    auto* signup = new wxButton(panel, wxID_ANY, L"註冊帳號");
    auto* guest = new wxButton(panel, wxID_ANY, L"訪客瀏覽");
    actions->Add(signup, 1, wxRIGHT, gap);
    actions->Add(guest, 1);
    form->Add(actions, 0, wxEXPAND);

    auto* demoLabel = new wxStaticText(panel, wxID_ANY, L"其他登入方式");
    demoLabel->SetForegroundColour(wxColour(19,88,71));
    form->Add(demoLabel, 0, wxTOP, 2 * gap);
    auto* demos = new wxBoxSizer(wxHORIZONTAL);
    auto* google = new wxButton(panel, wxID_ANY, L"Google 登入",
                                wxDefaultPosition, wxSize(-1,FromDIP(36)));
    auto* facebook = new wxButton(panel, wxID_ANY, L"FB 登入",
                                  wxDefaultPosition, wxSize(-1,FromDIP(36)));
    demos->Add(google, 1, wxRIGHT, gap);
    demos->Add(facebook, 1);
    form->Add(demos, 0, wxEXPAND | wxTOP, gap);
    roleInput->Bind(wxEVT_RADIOBOX, [this, google, facebook](wxCommandEvent&) {
        const bool buyer = roleInput->GetSelection() == 0;
        google->Enable(buyer);
        facebook->Enable(buyer);
    });
    auto demo = [this](const std::string& provider) {
        if (roleInput->GetSelection() != 0) return;
        std::string shown;
        if (!DemoForm(this, provider == "Facebook", shown)) return;
        if (controller.loginDemoBuyer(provider, shown)) openBookstore();
    };
    google->Bind(wxEVT_BUTTON, [demo](wxCommandEvent&) { demo("Google"); });
    facebook->Bind(wxEVT_BUTTON, [demo](wxCommandEvent&) { demo("Facebook"); });

    auto* body = new wxBoxSizer(wxVERTICAL);
    body->Add(form, 0, wxEXPAND | wxALL, margin);
    panel->SetSizer(body);
    auto* root = new wxBoxSizer(wxVERTICAL);
    root->Add(panel, 1, wxEXPAND);
    SetSizerAndFit(root);
    Centre();

    login->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnLogin(); });
    signup->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnRegister(); });
    guest->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnGuestBrowse(); });
    usernameInput->SetFocus();
}

void LoginFrame::OnLogin()
{
    wxString username = usernameInput->GetValue();
    username.Trim(true).Trim(false);
    if (username.IsEmpty())
    {
        showMessage(L"請輸入帳號。");
        usernameInput->SetFocus();
        return;
    }
    if (passwordInput->IsEmpty())
    {
        showMessage(L"請輸入密碼。");
        passwordInput->SetFocus();
        return;
    }

    const bool seller = roleInput->GetSelection() == 1;
    const bool ok = controller.login(username.ToStdString(wxConvUTF8),
        passwordInput->GetValue().ToStdString(wxConvUTF8), seller ? "Seller" : "Buyer");
    passwordInput->Clear();
    if (!ok)
    {
        showMessage(wxString(controller.lastError().c_str()));
        passwordInput->SetFocus();
        return;
    }

    if (controller.buyerSession())
    {
        openBookstore();
        return;
    }
    // 賣家工作區在後續階段實作。
    wxDialog session(this, wxID_ANY, L"登入成功");
    auto* layout = new wxBoxSizer(wxVERTICAL);
    const int pad = session.FromDIP(22);
    const bool isSeller = controller.roleName() == "Seller";
    const wxString name = wxString::FromUTF8(controller.displayName().c_str());
    auto* welcome = new wxStaticText(&session, wxID_ANY, wxEmptyString);
    welcome->SetLabelText(wxString(L"歡迎，") + name);
    welcome->SetFont(wxFont(wxFontInfo(16).Bold()));
    welcome->Wrap(session.FromDIP(340));
    layout->Add(welcome, 0, wxALL, pad);
    auto* info = new wxStaticText(&session, wxID_ANY, wxEmptyString);
    info->SetLabelText(wxString(isSeller ? L"賣家帳號  " : L"買家帳號  ") + username);
    info->Wrap(session.FromDIP(340));
    layout->Add(info, 0, wxLEFT | wxRIGHT | wxBOTTOM, pad);
    auto* signOut = new wxButton(&session, wxID_CANCEL, L"登出並返回登入頁",
                                 wxDefaultPosition, wxSize(session.FromDIP(270), -1));
    layout->Add(signOut, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, pad);
    session.SetSizerAndFit(layout);
    session.CentreOnParent();
    session.ShowModal();
    controller.logout();
    usernameInput->Clear();
    usernameInput->SetFocus();
}

void LoginFrame::OnRegister()
{
    const bool seller = roleInput->GetSelection() == 1;
    wxDialog dialog(this, wxID_ANY, seller ? L"賣家註冊" : L"買家註冊");
    auto* root = new wxBoxSizer(wxVERTICAL);
    auto* form = new wxBoxSizer(wxVERTICAL);
    const int gap = dialog.FromDIP(10);

    auto addField = [&](const wxString& label, long style = 0L) {
        form->Add(new wxStaticText(&dialog, wxID_ANY, label), 0, wxBOTTOM, gap / 2);
        auto* field = new wxTextCtrl(&dialog, wxID_ANY, wxEmptyString,
                                     wxDefaultPosition, wxSize(dialog.FromDIP(320), -1), style);
        form->Add(field, 0, wxEXPAND | wxBOTTOM, gap);
        return field;
    };

    auto* account = addField(L"帳號");
    account->ChangeValue(usernameInput->GetValue());
    auto* name = addField(seller ? L"商店名稱" : L"姓名");
    auto* email = addField(L"電子郵件");
    auto* phone = addField(L"電話");
    auto* password = addField(L"密碼", wxTE_PASSWORD);
    auto* confirm = addField(L"確認密碼", wxTE_PASSWORD);

    auto* buttons = new wxBoxSizer(wxHORIZONTAL);
    auto* cancel = new wxButton(&dialog, wxID_CANCEL, L"取消");
    auto* check = new wxButton(&dialog, wxID_ANY, L"確認註冊");
    buttons->Add(cancel, 1, wxRIGHT, gap);
    buttons->Add(check, 1);
    form->Add(buttons, 0, wxEXPAND | wxTOP, gap);
    root->Add(form, 1, wxEXPAND | wxALL, 2 * gap);
    dialog.SetSizerAndFit(root);
    dialog.CentreOnParent();
    check->SetDefault();
    account->SetFocus();

    // 表單通過檢查後，交由 AuthController 建立帳號。
    check->Bind(wxEVT_BUTTON, [&, account, name, email, phone, password, confirm, seller](wxCommandEvent&) {
        auto warn = [&](wxTextCtrl* field, const wxString& message) {
            wxMessageBox(message, L"請確認註冊資料", wxOK | wxICON_WARNING, &dialog);
            field->SetFocus();
        };
        auto trimmed = [](wxTextCtrl* field) {
            wxString value = field->GetValue();
            value.Trim(true).Trim(false);
            return value;
        };
        if (trimmed(account).IsEmpty())
            return warn(account, L"請輸入帳號。");
        if (trimmed(name).IsEmpty())
            return warn(name, seller ? L"請輸入商店名稱。" : L"請輸入姓名。");
        if (!ValidEmail(trimmed(email).ToStdWstring()))
            return warn(email, L"請確認電子郵件格式，例如 buyer@example.com。");
        if (!ValidPhone(trimmed(phone).ToStdWstring()))
            return warn(phone, L"電話請輸入 8 至 15 位數字，開頭可加 +。");
        if (trimmed(password).IsEmpty())
            return warn(password, L"請輸入密碼。");
        if (password->GetValue() != confirm->GetValue())
            return warn(confirm, L"兩次輸入的密碼不同。");
        const auto username = trimmed(account).ToStdString(wxConvUTF8);
        const auto displayName = trimmed(name).ToStdString(wxConvUTF8);
        const auto mail = trimmed(email).ToStdString(wxConvUTF8);
        const auto tel = trimmed(phone).ToStdString(wxConvUTF8);
        const auto hash = AuthController::makePasswordHash(
            password->GetValue().ToStdString(wxConvUTF8));
        if (hash.empty())
            return warn(password, L"密碼處理失敗，未建立帳號。");

        const bool saved = seller
            ? controller.registerSeller(Seller(username, hash, displayName, mail, tel))
            : controller.registerBuyer(Buyer(username, hash, displayName, mail, tel));
        if (!saved)
            return warn(account, wxString(controller.lastError().c_str()));
        password->Clear();
        confirm->Clear();
        dialog.EndModal(wxID_OK);
    });

    if (dialog.ShowModal() != wxID_OK)
        return;

    usernameInput->ChangeValue(account->GetValue().Trim(true).Trim(false));
    passwordInput->Clear();
    showMessage(L"註冊成功，請輸入密碼登入。");
    passwordInput->SetFocus();
}

void LoginFrame::OnGuestBrowse()
{
    controller.logout();
    openBookstore();
}

void LoginFrame::openBookstore()
{
    auto* store = new BuyerFrame(this, controller.buyerSession());
    store->Bind(wxEVT_CLOSE_WINDOW, [this,store](wxCloseEvent&) {
        controller.logout();
        usernameInput->Clear();
        passwordInput->Clear();
        Show();
        Raise();
        usernameInput->SetFocus();
        store->Destroy();
    });
    passwordInput->Clear();
    Hide();
    store->Show();
}

void LoginFrame::showMessage(const wxString& message)
{
    wxMessageBox(message, L"線上書局", wxOK | wxICON_INFORMATION, this);
}
