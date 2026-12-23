#include "GUI/Frames/SellerFrame.h"
#include <wx/notebook.h>
#include <initializer_list>
#include <utility>
#include <wx/numdlg.h>
#include <wx/datetime.h>

namespace {
    const wxColour green(19,88,71), paper(249,248,243);
    wxString u(const std::string& s) { return wxString::FromUTF8(s.c_str()); }
    wxString num(int n) { return wxString::Format(L"%d",n); }
    wxString dateText(long long t) {
        return wxDateTime(static_cast<time_t>(t)).Format(L"%Y-%m-%d %H:%M");
    }
    wxString statusText(const Order& o) {
        if (o.getStatus()=="Paid") return L"已付款";
        if (o.getStatus()=="Shipped") return L"已出貨";
        if (o.getStatus()=="Cancelled") return L"已取消";
        return L"待付款";
    }
    int selected(wxListCtrl* list) {
        long i=list->GetNextItem(-1,wxLIST_NEXT_ALL,wxLIST_STATE_SELECTED);
        return i<0 ? 0 : static_cast<int>(list->GetItemData(i));
    }
    void focusId(wxListCtrl* list,int id) {
        for (long i=0;i<list->GetItemCount();++i) {
            if (static_cast<int>(list->GetItemData(i))!=id) continue;
            list->SetItemState(i,wxLIST_STATE_SELECTED,wxLIST_STATE_SELECTED);
            list->EnsureVisible(i);
            break;
        }
    }
    wxStaticText* title(wxWindow* parent,const wxString& text,int size,const wxColour& colour) {
        auto* t=new wxStaticText(parent,wxID_ANY,wxEmptyString);
        t->SetLabelText(text);
        t->SetFont(wxFont(wxFontInfo(size).Bold()));
        t->SetForegroundColour(colour);
        return t;
    }
}

SellerFrame::SellerFrame(wxWindow* parent,const Seller& seller)
    : wxFrame(parent,wxID_ANY,L"線上書局  |  賣家中心"),controller(seller)
{
    auto* body=new wxPanel(this);
    body->SetBackgroundColour(paper);
    auto* root=new wxBoxSizer(wxVERTICAL);
    auto* header=new wxPanel(body);
    header->SetBackgroundColour(green);
    auto* bar=new wxBoxSizer(wxHORIZONTAL);
    const int gap=FromDIP(12);
    bar->Add(title(header,L"線上書局　／　賣家中心",15,*wxWHITE),0,wxALIGN_CENTER_VERTICAL|wxALL,gap);
    bar->AddStretchSpacer();
    auto* account=title(header,u(seller.getStoreName()).Left(16),11,*wxWHITE);
    account->SetToolTip(u(seller.getUsername()));
    bar->Add(account,0,wxALIGN_CENTER_VERTICAL|wxRIGHT,gap);
    auto* refresh=new wxButton(header,wxID_ANY,L"重新整理");
    auto* logout=new wxButton(header,wxID_ANY,L"登出");
    bar->Add(refresh,0,wxALIGN_CENTER_VERTICAL|wxRIGHT,gap);
    bar->Add(logout,0,wxALIGN_CENTER_VERTICAL|wxRIGHT,gap);
    header->SetSizer(bar);
    root->Add(header,0,wxEXPAND);
    overview=title(body,L"書店概況",11,green);
    root->Add(overview,0,wxALL,gap);
    auto* tabs=new wxNotebook(body,wxID_ANY);
    auto* shelf=new wxPanel(tabs);
    auto* sales=new wxPanel(tabs);
    tabs->AddPage(shelf,L"書籍管理");
    tabs->AddPage(sales,L"訂單管理");
    auto* bookBox=new wxBoxSizer(wxVERTICAL);
    auto* saleBox=new wxBoxSizer(wxVERTICAL);
    auto* actions=new wxBoxSizer(wxHORIZONTAL);
    auto* tools=new wxBoxSizer(wxHORIZONTAL);
    stockButton=new wxButton(shelf,wxID_ANY,L"調整庫存");
    listButton=new wxButton(shelf,wxID_ANY,L"上架");
    unlistButton=new wxButton(shelf,wxID_ANY,L"下架");
    shipButton=new wxButton(sales,wxID_ANY,L"確認出貨");
    actions->Add(title(shelf,L"可售數量 ＝ 實際庫存 − 已保留",10,green),0,wxALIGN_CENTER_VERTICAL);
    actions->AddStretchSpacer();
    actions->Add(stockButton,0,wxRIGHT,gap);
    actions->Add(listButton,0,wxRIGHT,gap);
    actions->Add(unlistButton);
    tools->Add(title(sales,L"選取訂單查看明細，僅已付款訂單可出貨。",10,green),0,wxALIGN_CENTER_VERTICAL);
    tools->AddStretchSpacer();
    tools->Add(shipButton);
    bookBox->Add(actions,0,wxALL|wxEXPAND,gap);
    saleBox->Add(tools,0,wxALL|wxEXPAND,gap);
    auto makeTable=[](wxWindow* page) {
        return new wxListCtrl(page,wxID_ANY,wxDefaultPosition,wxDefaultSize,
            wxLC_REPORT|wxLC_SINGLE_SEL|wxLC_HRULES);
    };
    products=makeTable(shelf);
    orders=makeTable(sales);
    auto columns=[this](wxListCtrl* grid,std::initializer_list<std::pair<const wchar_t*,int>> fields) {
        int j=0;
        for (auto [name,width]:fields)
            grid->InsertColumn(j++,name,wxLIST_FORMAT_LEFT,FromDIP(width));
    };
    columns(products,{{L"編號",60},{L"書名",200},{L"分類",95},{L"售價",90},
        {L"實際庫存",86},{L"已保留",76},{L"可售",65},{L"狀態",80}});
    columns(orders,{{L"訂單",82},{L"成立時間",166},{L"買家編號",94},{L"金額",105},
        {L"訂單狀態",102},{L"託運單號",160}});
    bookBox->Add(products,1,wxEXPAND|wxLEFT|wxRIGHT|wxBOTTOM,gap);
    saleBox->Add(orders,1,wxEXPAND|wxLEFT|wxRIGHT,gap);
    details=new wxTextCtrl(sales,wxID_ANY,wxEmptyString,wxDefaultPosition,
        FromDIP(wxSize(400,125)),wxTE_MULTILINE|wxTE_READONLY);
    saleBox->Add(details,0,wxEXPAND|wxALL,gap);
    shelf->SetSizer(bookBox);
    sales->SetSizer(saleBox);
    root->Add(tabs,1,wxEXPAND|wxLEFT|wxRIGHT|wxBOTTOM,gap);
    body->SetSizer(root);
    auto* layout=new wxBoxSizer(wxVERTICAL);
    layout->Add(body,1,wxEXPAND);
    SetSizer(layout);
    SetMinSize(FromDIP(wxSize(740,460)));
    SetSize(FromDIP(wxSize(940,630)));
    Centre();
    logout->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){Close();});
    refresh->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){reload();});
    products->Bind(wxEVT_LIST_ITEM_SELECTED,[this](wxListEvent&){selectBook();});
    products->Bind(wxEVT_LIST_ITEM_DESELECTED,[this](wxListEvent&){selectBook();});
    orders->Bind(wxEVT_LIST_ITEM_SELECTED,[this](wxListEvent&){selectOrder();});
    orders->Bind(wxEVT_LIST_ITEM_DESELECTED,[this](wxListEvent&){selectOrder();});
    stockButton->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){OnUpdateStock();});
    listButton->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){OnListProduct();});
    unlistButton->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){OnUnlistProduct();});
    shipButton->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){OnShip();});
    OnViewProducts();
    OnViewOrders();
    if (!controller.lastError().empty()) showMessage(u(controller.lastError()));
}

void SellerFrame::reload()
{
    const int book=selected(products), order=selected(orders);
    controller.refresh();
    OnViewProducts();
    OnViewOrders();
    focusId(products,book);
    focusId(orders,order);
    selectBook();
    selectOrder();
    if (!controller.lastError().empty()) showMessage(u(controller.lastError()));
}

void SellerFrame::OnViewProducts() { showProducts(controller.viewProducts()); }
void SellerFrame::OnViewOrders() { showOrders(controller.viewOrders()); }
void SellerFrame::showMessage(const wxString& message) {
    wxMessageBox(message,L"賣家中心",wxOK|wxICON_INFORMATION,this);
}

void SellerFrame::showProducts(const std::vector<Product>& books)
{
    products->DeleteAllItems();
    for (const auto& b : books) {
        auto i=products->InsertItem(products->GetItemCount(),num(b.getProductId()));
        products->SetItemData(i,b.getProductId());
        products->SetItem(i,1,u(b.getName()));
        products->SetItem(i,2,u(b.category()));
        products->SetItem(i,3,L"NT$ "+num(b.getPrice()));
        products->SetItem(i,4,num(b.stock()));
        products->SetItem(i,5,num(b.getReservedQuantity()));
        products->SetItem(i,6,num(b.getAvailableStock()));
        products->SetItem(i,7,!b.listed()?L"已下架":b.getAvailableStock()?L"上架中":L"售罄");
        if (!b.listed()) products->SetItemTextColour(i,wxColour(106,112,111));
        else if (!b.getAvailableStock()) products->SetItemTextColour(i,wxColour(164,62,28));
    }
    selectBook();
}

void SellerFrame::showOrders(const std::vector<Order>& list)
{
    orders->DeleteAllItems();
    int ready=0, active=0;
    for (auto it=list.rbegin();it!=list.rend();++it) {
        auto i=orders->InsertItem(orders->GetItemCount(),L"#"+num(it->orderId));
        orders->SetItemData(i,it->orderId);
        orders->SetItem(i,1,dateText(it->createdAt));
        orders->SetItem(i,2,num(it->buyerId));
        orders->SetItem(i,3,L"NT$ "+num(it->getTotal()));
        orders->SetItem(i,4,statusText(*it));
        if (it->shipment) orders->SetItem(i,5,u(it->shipment->trackingNumber));
        if (it->getStatus()=="Paid") { ++ready; orders->SetItemTextColour(i,green); }
    }
    for (const auto& b : controller.viewProducts()) if (b.listed()) ++active;
    if (controller.viewProducts().empty())
        overview->SetLabelText(L"目前沒有可管理的書籍與訂單。");
    else overview->SetLabelText(wxString::Format(L"上架書籍  %d 種　　 訂單總數  %d 筆　　 待出貨  %d 筆",
        active,static_cast<int>(list.size()),ready));
    GetSizer()->Layout();
    selectOrder();
}

void SellerFrame::selectBook()
{
    const int id=selected(products);
    stockButton->Disable(); listButton->Disable(); unlistButton->Disable();
    for (const auto& b : controller.viewProducts()) if (b.getProductId()==id) {
        stockButton->Enable();
        listButton->Enable(!b.listed());
        unlistButton->Enable(b.listed());
    }
}

void SellerFrame::selectOrder()
{
    shipButton->Disable();
    details->ChangeValue(controller.viewOrders().empty()?L"尚無訂單。":L"請選取上方訂單。");
    const int id=selected(orders);
    for (const auto& o : controller.viewOrders()) if (o.orderId==id) {
        wxString info=L"訂單 #"+num(id)+L"　"+statusText(o)+L"　合計 NT$ "+num(o.getTotal())+L"\n";
        if (o.shipment) info+=L"託運單號　"+u(o.shipment->trackingNumber)+L"　出貨時間　"+dateText(o.shipment->shippedAt)+L"\n";
        for (const auto& item:o.getItems())
            info+=u(item.productNameSnapshot)+wxString::Format(L"　%d 本 × NT$ %d = NT$ %d\n",
                item.quantity,item.unitPrice,item.getSubtotal());
        details->ChangeValue(info);
        details->ShowPosition(0);
        shipButton->Enable(o.getStatus()=="Paid");
    }
}

void SellerFrame::result(bool ok,const wxString& message,int id)
{
    OnViewProducts();
    OnViewOrders();
    focusId(products,id);
    selectBook();
    showMessage(ok?message:u(controller.lastError()));
}

void SellerFrame::OnUpdateStock()
{
    const int id=selected(products);
    for (const auto& b:controller.viewProducts()) if (b.getProductId()==id) {
        long n=wxGetNumberFromUser(u(b.getName())+wxString::Format(
            L"\n請輸入盤點後的庫存總數，含已保留的 %d 本。",b.getReservedQuantity()),
            L"實際庫存",L"調整庫存",b.stock(),b.getReservedQuantity(),100,this);
        if (n>=0) result(controller.updateStock(id,static_cast<int>(n)),L"庫存已更新。",id);
        return;
    }
}

void SellerFrame::OnListProduct()
{
    const int id=selected(products);
    if (id) result(controller.listProduct(id),L"書籍已上架。",id);
}

void SellerFrame::OnUnlistProduct()
{
    const int id=selected(products);
    if (id && wxMessageBox(L"下架後，買家將無法搜尋或新購此書。確定下架？",
        L"下架書籍",wxYES_NO|wxNO_DEFAULT|wxICON_QUESTION,this)==wxYES)
        result(controller.unlistProduct(id),L"書籍已下架。",id);
}

void SellerFrame::OnShip()
{
    const int id=selected(orders);
    if (!id || wxMessageBox(wxString::Format(L"確定將訂單 #%d 標記為已出貨？\n系統會建立託運單號，不會通知外部物流公司。",id),
        L"確認出貨",wxYES_NO|wxNO_DEFAULT|wxICON_QUESTION,this)!=wxYES) return;
    const auto state=controller.shipOrder(id);
    OnViewProducts();
    OnViewOrders();
    focusId(orders,id);
    selectOrder();
    if (state=="Success") showMessage(L"出貨成功，託運單號為 SHIP-"+num(id));
    else if (state=="NotAllowed") showMessage(L"目前訂單不允許出貨。");
    else showMessage(u(controller.lastError()));
}
