#pragma once
#include <wx/wx.h>
#include <wx/listctrl.h>
#include "Backend/Controllers/SellerController.h"

class SellerFrame : public wxFrame {
    SellerController controller;
    wxListCtrl *products, *orders;
    wxStaticText *overview;
    wxTextCtrl *details;
    wxButton *stockButton, *listButton, *unlistButton, *shipButton;
    void selectBook();
    void selectOrder();
    void reload();
    void result(bool ok, const wxString& message, int id);
public:
    SellerFrame(wxWindow* parent, const Seller& seller);
    void OnViewProducts();
    void OnUpdateStock();
    void OnListProduct();
    void OnUnlistProduct();
    void OnViewOrders();
    void OnShip();
    void showProducts(const std::vector<Product>& books);
    void showOrders(const std::vector<Order>& list);
    void showMessage(const wxString& message);
};
