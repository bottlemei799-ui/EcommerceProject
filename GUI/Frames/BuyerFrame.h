#pragma once
#include <wx/wx.h>
#include <wx/listctrl.h>
#include "Backend/Controllers/BuyerController.h"

class BuyerFrame : public wxFrame
{
    BuyerController controller;
    wxTextCtrl* keyword;
    wxChoice* category;
    wxStaticText* heading;
    wxListCtrl* shelf;
    wxButton* detail;
    wxDialog* cartDialog = nullptr;
    wxButton* cartButton = nullptr;
    void refreshCart();
    wxDialog* orderDialog = nullptr;
    int selectedOrderId = 0;
    int selectedProductId = 0;
    std::vector<Product> visibleBooks;
    void showSelection();
    void showBook(const Product& book);
public:
    void showCart(const Cart& cart);
    void OnAddToCart();
    void OnUpdateQuantity();
    void OnRemoveItem();
    void OnCheckout();
    void OnViewOrders();
    void OnPayment();
    BuyerFrame(wxWindow* parent, const std::optional<Buyer>& buyer);
    void OnSearchProduct();
    void showProducts(const std::vector<Product>& products);
};
