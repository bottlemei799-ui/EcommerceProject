#include "GUI/Frames/LoginFrame.h"

class EcommerceApp : public wxApp
{
public:
    bool OnInit() override
    {
        if (!wxApp::OnInit())
            return false;

        auto* window = new LoginFrame();

        SetTopWindow(window);
        window->Show();

        return true;
    }
};

wxIMPLEMENT_APP(EcommerceApp);