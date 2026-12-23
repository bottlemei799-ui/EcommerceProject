#pragma once
#include <wx/wx.h>

#include "Backend/Controllers/AuthController.h"

class LoginFrame : public wxFrame
{
public:
    LoginFrame();

    // 保留 UML 中無參數的事件方法，由 Bind 的 lambda 接收 wx 事件。
    void OnLogin();
    void OnRegister();
    void OnGuestBrowse();
    void showMessage(const wxString& message);

private:
    void openBookstore();
    AuthController controller;
    wxTextCtrl* usernameInput = nullptr;
    wxTextCtrl* passwordInput = nullptr;
    wxRadioBox* roleInput = nullptr;
};
