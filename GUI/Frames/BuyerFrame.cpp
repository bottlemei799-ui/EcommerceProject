#include "GUI/Frames/BuyerFrame.h"
#include <wx/utils.h>
#include <wx/numdlg.h>
#include <wx/datetime.h>
#include <algorithm>
#include <set>

namespace
{
    const wxColour ink(25,55,50), green(19,88,71), paper(249,248,243);
    wxString u(const std::string& s) { return wxString::FromUTF8(s.c_str()); }

    wxStaticText* label(wxWindow* parent, const wxString& text, int size, wxColour color, bool bold=false)
    {
        auto* t = new wxStaticText(parent, wxID_ANY, wxEmptyString);
        t->SetFont(wxFont(wxFontInfo(size).Bold(bold)));
        t->SetForegroundColour(color);
        t->SetLabelText(text);
        return t;
    }

}

BuyerFrame::BuyerFrame(wxWindow* parent, const std::optional<Buyer>& buyer)
    : wxFrame(parent, wxID_ANY, L"線上書局  |  中文書"), controller(buyer)
{
    auto* panel = new wxPanel(this);
    panel->SetBackgroundColour(paper);
    auto* root = new wxBoxSizer(wxVERTICAL);
    auto* top = new wxPanel(panel);
    top->SetBackgroundColour(green);
    auto* bar = new wxBoxSizer(wxHORIZONTAL);
    const int pad = FromDIP(18);
    bar->Add(label(top,L"線上書局",18,*wxWHITE,true),0,wxALIGN_CENTER_VERTICAL|wxALL,pad);
    const auto who = controller.isGuest() ? wxString(L"訪客") : u(buyer->getFullName());
    auto* identity = new wxStaticText(top, wxID_ANY, wxEmptyString, wxDefaultPosition,
        wxDefaultSize, wxALIGN_RIGHT | wxST_ELLIPSIZE_MIDDLE | wxST_NO_AUTORESIZE);
    identity->SetForegroundColour(*wxWHITE);
    identity->SetLabelText(who);
    identity->SetToolTip(who);
    identity->SetMinSize(FromDIP(wxSize(60,24)));
    bar->Add(identity,1,wxALIGN_CENTER_VERTICAL|wxRIGHT,pad);
    if (!controller.isGuest()) {
        cartButton = new wxButton(top,wxID_ANY,L"購物車 (0)",wxDefaultPosition,FromDIP(wxSize(112,32)));
        auto* history = new wxButton(top,wxID_ANY,L"我的訂單");
        bar->Add(cartButton,0,wxALIGN_CENTER_VERTICAL|wxRIGHT,FromDIP(8));
        bar->Add(history,0,wxALIGN_CENTER_VERTICAL|wxRIGHT,FromDIP(8));
        cartButton->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){ showCart(controller.getCart()); });
        history->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){ OnViewOrders(); });
    }
    auto* exitButton = new wxButton(top,wxID_ANY,controller.isGuest()?L"返回登入":L"登出");
    bar->Add(exitButton,0,wxALIGN_CENTER_VERTICAL|wxRIGHT,pad);
    top->SetSizer(bar);
    root->Add(top,0,wxEXPAND);

    auto* search = new wxBoxSizer(wxHORIZONTAL);
    category = new wxChoice(panel,wxID_ANY);
    for (const auto* item : {L"全部分類", L"文學小說", L"自然科普", L"哲學思考", L"電腦資訊", L"生活旅行"})
        category->Append(item);
    category->SetSelection(0);
    keyword = new wxTextCtrl(panel,wxID_ANY,wxEmptyString,wxDefaultPosition,wxDefaultSize,wxTE_PROCESS_ENTER);
    keyword->SetHint(L"搜尋書名、作者、賣家或內容");
    auto* go = new wxButton(panel,wxID_ANY,L"搜尋");
    auto* reset = new wxButton(panel,wxID_ANY,L"全部書籍");
    search->Add(category,0,wxALIGN_CENTER_VERTICAL|wxRIGHT,FromDIP(8));
    search->Add(keyword,1,wxALIGN_CENTER_VERTICAL|wxRIGHT,FromDIP(8));
    search->Add(go,0,wxALIGN_CENTER_VERTICAL|wxRIGHT,FromDIP(8));
    search->Add(reset,0,wxALIGN_CENTER_VERTICAL);
    root->Add(search,0,wxEXPAND|wxALL,pad);
    heading = label(panel,L"全部書籍",13,ink,true);
    root->Add(heading,0,wxLEFT|wxBOTTOM,pad);
    shelf = new wxListCtrl(panel,wxID_ANY,wxDefaultPosition,wxDefaultSize,
                           wxLC_REPORT | wxLC_SINGLE_SEL | wxLC_HRULES);
    shelf->SetBackgroundColour(*wxWHITE);
    shelf->SetForegroundColour(ink);
    shelf->SetFont(wxFont(wxFontInfo(11)));
    shelf->InsertColumn(0,L"書名",wxLIST_FORMAT_LEFT,FromDIP(210));
    shelf->InsertColumn(1,L"作者",wxLIST_FORMAT_LEFT,FromDIP(105));
    shelf->InsertColumn(2,L"分類",wxLIST_FORMAT_LEFT,FromDIP(112));
    shelf->InsertColumn(3,L"售價",wxLIST_FORMAT_RIGHT,FromDIP(105));
    shelf->InsertColumn(4,L"可購買數量",wxLIST_FORMAT_RIGHT,FromDIP(120));
    shelf->InsertColumn(5,L"賣家",wxLIST_FORMAT_LEFT,FromDIP(145));
    root->Add(shelf,1,wxEXPAND|wxLEFT|wxRIGHT,pad);
    auto* actions = new wxBoxSizer(wxHORIZONTAL);
    actions->Add(label(panel,L"雙擊書名可查看簡介",10,ink),0,wxALIGN_CENTER_VERTICAL);
    actions->AddStretchSpacer();
    detail = new wxButton(panel,wxID_ANY,L"查看簡介");
    detail->Disable();
    actions->Add(detail);
    if (!controller.isGuest()) {
        auto* add = new wxButton(panel,wxID_ANY,L"加入購物車");
        actions->Add(add,0,wxLEFT,FromDIP(10));
        add->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){ OnAddToCart(); });
    }
    root->Add(actions,0,wxEXPAND|wxALL,pad);
    detail->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){ showSelection(); });
    shelf->Bind(wxEVT_LIST_ITEM_ACTIVATED,[this](wxListEvent&){ showSelection(); });
    shelf->Bind(wxEVT_LIST_ITEM_SELECTED,[this](wxListEvent&){ detail->Enable(); });
    shelf->Bind(wxEVT_LIST_ITEM_DESELECTED,[this](wxListEvent&){ detail->Disable(); });
    shelf->Bind(wxEVT_SIZE,[this](wxSizeEvent& e){
        const int available = shelf->GetClientSize().x - FromDIP(593);
        const int width = (std::max)(FromDIP(160),available);
        if (shelf->GetColumnWidth(0) != width) shelf->SetColumnWidth(0,width);
        e.Skip();
    });
    panel->SetSizer(root);
    auto* outer = new wxBoxSizer(wxVERTICAL);
    outer->Add(panel,1,wxEXPAND);
    SetSizer(outer);
    SetMinSize(FromDIP(wxSize(665,390)));
    const auto area = wxGetClientDisplayRect();
    const auto preferred = FromDIP(wxSize(990,760));
    SetSize((std::min)(preferred.x, area.width), (std::min)(preferred.y, area.height));
    CentreOnScreen();
    go->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){OnSearchProduct();});
    keyword->Bind(wxEVT_TEXT_ENTER,[this](wxCommandEvent&){OnSearchProduct();});
    category->Bind(wxEVT_CHOICE,[this](wxCommandEvent&){OnSearchProduct();});
    reset->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){
        keyword->Clear(); category->SetSelection(0); OnSearchProduct();
    });
    exitButton->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){Close();});

    Layout();
    OnSearchProduct();
    if (!controller.lastError().empty())
        wxMessageBox(u(controller.lastError()), L"訂單讀取異常", wxOK | wxICON_WARNING, this);
}

void BuyerFrame::OnSearchProduct()
{
    wxString text = keyword->GetValue();
    text.Trim(true).Trim(false);
    auto books = controller.searchProducts(text.ToStdString(wxConvUTF8));
    if (category->GetSelection() > 0)
    {
        const auto selected = category->GetStringSelection().ToStdString(wxConvUTF8);
        std::erase_if(books,[&](const Product& b){return b.category()!=selected;});
    }
    showProducts(books);
}

void BuyerFrame::showProducts(const std::vector<Product>& products)
{
    shelf->Freeze();
    shelf->DeleteAllItems();
    detail->Disable();
    visibleBooks = products;
    wxString title = category->GetSelection()>0 ? category->GetStringSelection() : wxString(L"全部書籍");
    if (!keyword->GetValue().IsEmpty()) title = L"搜尋結果";
    heading->SetLabel(products.empty() ? wxString(L"找不到符合的書籍，請更換關鍵字或分類。")
        : title + wxString::Format(L"    %d 本",static_cast<int>(products.size())));
    for (const auto& book : products)
    {
        const long row = shelf->InsertItem(shelf->GetItemCount(),u(book.getName()));
        shelf->SetItem(row,1,u(book.author()));
        shelf->SetItem(row,2,u(book.category()));
        shelf->SetItem(row,3,wxString::Format(L"NT$ %d",book.getPrice()));
        const int stock = book.getAvailableStock();
        shelf->SetItem(row,4,stock > 0 ? wxString::Format(L"%d 本",stock) : wxString(L"暫時缺貨"));
        shelf->SetItem(row,5,u(book.getSeller().getStoreName()));
        if (row % 2) shelf->SetItemBackgroundColour(row,wxColour(242,247,244));
        if (!stock) shelf->SetItemTextColour(row,wxColour(156,60,37));
    }
    if (!visibleBooks.empty()) shelf->EnsureVisible(0);
    heading->GetParent()->Layout();
    shelf->Thaw();
}

void BuyerFrame::showSelection()
{
    const long row = shelf->GetNextItem(-1,wxLIST_NEXT_ALL,wxLIST_STATE_SELECTED);
    if (row >= 0 && static_cast<size_t>(row) < visibleBooks.size())
        showBook(visibleBooks[static_cast<size_t>(row)]);
}

void BuyerFrame::showBook(const Product& book)
{
    wxDialog dialog(this,wxID_ANY,L"書籍簡介");
    auto* body = new wxBoxSizer(wxHORIZONTAL);
    auto* details = new wxBoxSizer(wxVERTICAL);
    const int pad = dialog.FromDIP(20);

    details->Add(label(&dialog,u(book.getName()),16,ink,true),0,wxBOTTOM,pad/2);
    details->Add(label(&dialog,u(book.author())+L"   /   "+u(book.category()),10,green),0,wxBOTTOM,pad);
    details->Add(label(&dialog,L"賣家　"+u(book.getSeller().getStoreName()),10,ink),0,wxBOTTOM,pad);
    auto* summary = label(&dialog,u(book.summary()),11,ink);
    summary->Wrap(dialog.FromDIP(310));
    details->Add(summary,0,wxBOTTOM,pad);
    const auto stock = book.getAvailableStock();
    const auto availability = stock ? wxString::Format(L"可購買 %d 本",stock) : wxString(L"暫時缺貨");
    details->Add(label(&dialog,wxString::Format(L"NT$ %d    ",book.getPrice())+availability,11,green,true),0,wxBOTTOM,pad);
    details->Add(new wxButton(&dialog,wxID_OK,L"返回清單"),0,wxALIGN_RIGHT);
    body->Add(details,0,wxALL,pad);
    dialog.SetSizerAndFit(body);
    dialog.CentreOnParent();
    dialog.ShowModal();
}

void BuyerFrame::refreshCart()
{
    if (cartButton) cartButton->SetLabel(wxString::Format(L"購物車 (%d)",controller.getCart().count()));
}

void BuyerFrame::OnAddToCart()
{
    const long row=shelf->GetNextItem(-1,wxLIST_NEXT_ALL,wxLIST_STATE_SELECTED);
    if (row<0 || static_cast<size_t>(row)>=visibleBooks.size()) {
        wxMessageBox(L"請先選取一本書。",L"加入購物車",wxOK,this); return;
    }
    const auto& book=visibleBooks[row];
    int remaining=book.getAvailableStock();
    for (const auto& item:controller.getCart().getItems())
        if (item.getProduct().getProductId()==book.getProductId()) remaining-=item.getQuantity();
    if (remaining<=0) {
        wxMessageBox(L"這本書已缺貨或購物車數量已達庫存上限。", L"無法加入",wxOK,this); return;
    }
    long n=wxGetNumberFromUser(u(book.getName())+wxString::Format(L"　每本 NT$ %d",book.getPrice()),
        wxString::Format(L"數量（1 至 %d 本）",remaining),L"加入購物車",1,1,remaining,this);
    if (n<1) return;
    if (!controller.addToCart(book.getProductId(),static_cast<int>(n)))
        wxMessageBox(L"數量超過目前可購買的庫存。",L"無法加入",wxOK,this);
    refreshCart();
}

void BuyerFrame::OnUpdateQuantity()
{
    const int productId = selectedProductId;
    for (const auto& item:controller.getCart().getItems()) {
        if (item.getProduct().getProductId()!=productId) continue;
        int maximum=0;
        for (const auto& p:controller.searchProducts(""))
            if (p.getProductId()==productId) maximum=p.getAvailableStock();
        if (!maximum) {
            wxMessageBox(L"這本書目前無庫存，請移除此項。",L"購物車",wxOK,cartDialog);return;
        }
        long n=wxGetNumberFromUser(u(item.getProduct().getName()),wxString::Format(L"數量（1 至 %d 本）",maximum),
            L"修改數量",(std::min)(item.getQuantity(),maximum),1,maximum,cartDialog);
        if (n>0 && !controller.updateCartItem(productId,static_cast<int>(n)))
            wxMessageBox(L"數量超過庫存。",L"購物車",wxOK,cartDialog);
        return;
    }
}

void BuyerFrame::OnRemoveItem()
{
    controller.removeCartItem(selectedProductId);
}

void BuyerFrame::showCart(const Cart& cart)
{
    wxDialog dlg(this,wxID_ANY,L"購物車");
    auto* box=new wxBoxSizer(wxVERTICAL);
    const int pad=FromDIP(16);
    dlg.SetBackgroundColour(paper);
    auto* total=label(&dlg,L"購物車",14,green,true);
    box->Add(total,0,wxALL,pad);
    auto* list=new wxListCtrl(&dlg,wxID_ANY,wxDefaultPosition,FromDIP(wxSize(710,235)),
                              wxLC_REPORT|wxLC_SINGLE_SEL|wxLC_HRULES);
    list->EnableCheckBoxes(true);
    list->InsertColumn(0,L"勾選書籍",wxLIST_FORMAT_LEFT,FromDIP(215));
    list->InsertColumn(1,L"單價",wxLIST_FORMAT_RIGHT,FromDIP(100));
    list->InsertColumn(2,L"數量",wxLIST_FORMAT_RIGHT,FromDIP(80));
    list->InsertColumn(3,L"小計",wxLIST_FORMAT_RIGHT,FromDIP(120));
    list->InsertColumn(4,L"賣家",wxLIST_FORMAT_LEFT,FromDIP(145));
    box->Add(list,1,wxEXPAND|wxLEFT|wxRIGHT,pad);
    auto* options = new wxBoxSizer(wxHORIZONTAL);
    auto* hint=label(&dlg,L"請勾選同一賣家的書籍。",10,green,true);
    auto* same=new wxButton(&dlg,wxID_ANY,L"勾選同店");
    auto* clear=new wxButton(&dlg,wxID_ANY,L"取消勾選");
    options->Add(hint,0,wxALIGN_CENTER_VERTICAL);
    options->AddStretchSpacer();
    options->Add(same,0,wxRIGHT,pad/2);
    options->Add(clear);
    box->Add(options,0,wxEXPAND|wxLEFT|wxRIGHT|wxTOP,pad);
    box->Add(label(&dlg,controller.isDemo()?L"登出後，購物車與本次訂單將一併清除。":L"結帳後保留庫存，訂單為待付款。登出會清空未結帳商品。",10,ink),
             0,wxLEFT|wxRIGHT|wxTOP,pad);
    auto* buttons=new wxBoxSizer(wxHORIZONTAL);
    auto* edit=new wxButton(&dlg,wxID_ANY,L"修改數量");
    auto* remove=new wxButton(&dlg,wxID_ANY,L"移除");
    auto* back=new wxButton(&dlg,wxID_CANCEL,L"繼續選購");
    auto* submit=new wxButton(&dlg,wxID_ANY,L"結帳所選");
    buttons->Add(edit,0,wxRIGHT,pad/2);
    buttons->Add(remove);
    buttons->AddStretchSpacer();
    buttons->Add(back,0,wxRIGHT,pad/2);
    buttons->Add(submit);
    box->Add(buttons,0,wxEXPAND|wxALL,pad);
    dlg.SetSizerAndFit(box);
    // 勾選決定結帳範圍，反白列僅供調整數量與移除。
    std::set<int> ids;
    bool rebuilding=false;
    auto update=[&]() {
        if (rebuilding) return;
        ids.clear();
        std::string store;
        bool mixed=false;
        int count=0, amount=0;
        for (long row=0;row<list->GetItemCount();++row) {
            if (!list->IsItemChecked(row)) continue;
            const auto& line=cart.getItems().at(static_cast<size_t>(row));
            const auto& product=line.getProduct();
            const auto& key=product.getSeller().getUsername();
            if (store.empty()) store=key;
            else if (store!=key) mixed=true;
            ids.insert(product.getProductId());
            count+=line.getQuantity();
            amount+=line.getSubtotal();
        }
        total->SetLabelText(wxString::Format(L"購物車 %d 本　　 已勾選 %d 本　　 合計 NT$ %d",
            cart.count(),count,amount));
        hint->SetForegroundColour(mixed ? wxColour(165,55,28) : green);
        if (mixed) hint->SetLabelText(L"已勾選不同賣家，請分開結帳。");
        else if (ids.empty()) hint->SetLabelText(cart.count()?L"勾選書籍後，可一次選取同店商品。":L"購物車是空的。");
        else hint->SetLabelText(L"只結帳勾選的商品，其餘書籍會保留。");
        same->Enable(!mixed && !ids.empty());
        clear->Enable(!ids.empty());
        submit->Enable(!mixed && !ids.empty());
        dlg.Layout();
    };
    auto fill=[&](){
        rebuilding=true;
        list->DeleteAllItems();
        for (const auto& item:cart.getItems()) {
            const long row=list->InsertItem(list->GetItemCount(),u(item.getProduct().getName()));
            if (ids.contains(item.getProduct().getProductId())) list->CheckItem(row,true);
            list->SetItem(row,4,u(item.getProduct().getSeller().getStoreName()));
            list->SetItem(row,1,wxString::Format(L"NT$ %d",item.getUnitPrice()));
            list->SetItem(row,2,wxString::Format(L"%d 本",item.getQuantity()));
            list->SetItem(row,3,wxString::Format(L"NT$ %d",item.getSubtotal()));
        }
        const bool any=cart.count()>0;
        edit->Enable(any);
        remove->Enable(any);
        rebuilding=false;
        update();
        refreshCart();
    };
    list->Bind(wxEVT_LIST_ITEM_CHECKED,[&](wxListEvent&){update();});
    list->Bind(wxEVT_LIST_ITEM_UNCHECKED,[&](wxListEvent&){update();});
    clear->Bind(wxEVT_BUTTON,[&](wxCommandEvent&){
        rebuilding=true;
        for (long i=0;i<list->GetItemCount();++i) list->CheckItem(i,false);
        rebuilding=false;
        update();
    });
    same->Bind(wxEVT_BUTTON,[&](wxCommandEvent&){
        std::string key;
        for (const auto& item:cart.getItems())
            if (ids.contains(item.getProduct().getProductId())) {
                key=item.getProduct().getSeller().getUsername();
                break;
            }
        if (key.empty()) return;
        rebuilding=true;
        long i=0;
        for (const auto& item:cart.getItems())
            list->CheckItem(i++,item.getProduct().getSeller().getUsername()==key);
        rebuilding=false;
        update();
    });
    auto selected=[&](){
        long row=list->GetNextItem(-1,wxLIST_NEXT_ALL,wxLIST_STATE_SELECTED);
        if (row<0 || static_cast<size_t>(row)>=cart.getItems().size()) {
            wxMessageBox(L"請點一下書名反白該列，再修改數量或移除。",L"購物車",wxOK,&dlg);return -1;
        }
        return cart.getItems()[row].getProduct().getProductId();
    };
    edit->Bind(wxEVT_BUTTON,[&](wxCommandEvent&){selectedProductId=selected();if(selectedProductId>0){OnUpdateQuantity();fill();}});
    remove->Bind(wxEVT_BUTTON,[&](wxCommandEvent&){selectedProductId=selected();if(selectedProductId>0){OnRemoveItem();fill();}});
    submit->Bind(wxEVT_BUTTON,[&](wxCommandEvent&){
        update();
        if (!submit->IsEnabled() || ids.empty()) return;
        const Cart batch=cart.subset(ids,true);
        const auto seller=u(batch.getItems().front().getProduct().getSeller().getStoreName());
        const auto prompt=L"賣家　"+seller+wxString::Format(
            L"\n本次結帳 %d 本，合計 NT$ %d。\n其餘 %d 本將保留在購物車。\n\n確認送出訂單？",
            batch.count(),batch.calculateTotal(),cart.count()-batch.count());
        if (wxMessageBox(prompt,L"確認結帳",wxYES_NO|wxNO_DEFAULT|wxICON_QUESTION,&dlg)!=wxYES) return;
        controller.setCheckoutSelection(ids);
        const int before=cart.count();
        OnCheckout();
        if (cart.count()<before) {
            ids.clear();
            if (cart.count()==0) dlg.EndModal(wxID_OK);
            else fill();
        }
    });
    fill();
    dlg.CentreOnParent();
    cartDialog = &dlg;
    dlg.ShowModal();
    cartDialog = nullptr;
}

void BuyerFrame::OnViewOrders()
{
    const auto& orders = controller.viewOrders();
    if (orders.empty()) { wxMessageBox(L"目前沒有訂單。",L"我的訂單",wxOK,this); return; }
    wxDialog dlg(this,wxID_ANY,L"我的訂單");
    orderDialog = &dlg;
    dlg.SetBackgroundColour(paper);
    auto* box = new wxBoxSizer(wxVERTICAL);
    box->Add(label(&dlg,L"我的訂單",16,green,true),0,wxALL,FromDIP(16));
    auto* pick = new wxChoice(&dlg,wxID_ANY);
    auto* text = new wxTextCtrl(&dlg,wxID_ANY,wxEmptyString,wxDefaultPosition,
        FromDIP(wxSize(460,220)),wxTE_MULTILINE|wxTE_READONLY);
    auto* pay = new wxButton(&dlg,wxID_ANY,L"前往付款");
    box->Add(pick,0,wxEXPAND|wxLEFT|wxRIGHT,FromDIP(16));
    box->Add(text,1,wxEXPAND|wxALL,FromDIP(16));
    box->Add(label(&dlg,controller.isDemo() ? L"本次訂單僅保留至登出，不會實際扣款。" :
        L"本機交易不會實際扣款。付款失敗時，系統會取消訂單。",10,ink),
        0,wxLEFT|wxRIGHT,FromDIP(16));
    auto* buttons = new wxBoxSizer(wxHORIZONTAL);
    buttons->AddStretchSpacer();
    buttons->Add(new wxButton(&dlg,wxID_CANCEL,L"返回"),0,wxRIGHT,FromDIP(10));
    buttons->Add(pay);
    box->Add(buttons,0,wxEXPAND|wxALL,FromDIP(16));

    auto refresh = [&](int preferred) {
        const auto& list = controller.viewOrders();
        pick->Clear();
        pay->Disable();
        text->Clear();
        if (list.empty()) return;
        int index = 0;
        for (auto it = list.rbegin(); it != list.rend(); ++it) {
            const wxString status = it->getStatus()=="Shipped" ? L"已出貨" : it->getStatus()=="Paid" ? L"已付款" :
                (it->getStatus()=="Cancelled" ? L"已取消" : L"待付款");
            int pos = pick->Append(wxString::Format(L"#%d　",it->orderId) + status +
                wxString::Format(L"　NT$ %d",it->getTotal()));
            if (it->orderId == preferred) index = pos;
        }
        pick->SetSelection(index);
        const auto& order = list[list.size()-1-index];
        selectedOrderId = order.orderId;
        wxString info = L"下單時間　";
        info += wxDateTime(static_cast<time_t>(order.createdAt)).Format(L"%Y-%m-%d %H:%M");
        info += L"\n\n";
        for (const auto& item : order.getItems())
            info += u(item.productNameSnapshot) + wxString::Format(L"　%d 本 × NT$ %d = NT$ %d\n",
                item.quantity,item.unitPrice,item.getSubtotal());
        info += wxString::Format(L"\n合計　NT$ %d\n\n",order.getTotal());
        if (!order.payment) {
            info += L"已保留庫存，請選擇「前往付款」。";
            pay->Enable();
        } else if (order.payment->status=="Success") {
            info += L"付款成功　交易編號 " + u(order.payment->transactionId) + L"\n付款時間　";
            info += wxDateTime(static_cast<time_t>(order.payment->paidAt)).Format(L"%Y-%m-%d %H:%M");
            if (order.shipment) {
                info += L"\n託運單號　" + u(order.shipment->trackingNumber);
                info += L"\n出貨時間　" + wxDateTime(static_cast<time_t>(order.shipment->shippedAt)).Format(L"%Y-%m-%d %H:%M");
            }
        } else info += L"付款失敗，訂單已取消，保留庫存已釋放。";
        text->ChangeValue(info);
        text->ShowPosition(0);
    };
    pick->Bind(wxEVT_CHOICE,[&](wxCommandEvent& event){
        const auto& list = controller.viewOrders();
        const int i = event.GetSelection();
        if (i >= 0 && static_cast<size_t>(i) < list.size()) refresh(list[list.size()-1-i].orderId);
    });
    pay->Bind(wxEVT_BUTTON,[&](wxCommandEvent&){
        OnPayment();
        refresh(selectedOrderId);
    });
    refresh(0);
    dlg.SetSizerAndFit(box);
    dlg.CentreOnParent();
    dlg.ShowModal();
    orderDialog = nullptr;
}

void BuyerFrame::OnPayment()
{
    if (!orderDialog) return;
    int amount = 0;
    for (const auto& o : controller.viewOrders())
        if (o.orderId == selectedOrderId) amount = o.getTotal();
    if (!amount) return;
    wxMessageDialog confirm(orderDialog,
        wxString::Format(L"訂單 #%d　NT$ %d\n\n本機交易不會實際扣款。付款失敗時，訂單將自動取消。\n選擇「返回」可保留待付款狀態。",selectedOrderId,amount),
        L"確認付款",wxYES_NO|wxCANCEL|wxICON_QUESTION);
    confirm.SetYesNoCancelLabels(L"確認付款",L"付款失敗",L"返回");
    const int choice = confirm.ShowModal();
    if (choice != wxID_YES && choice != wxID_NO) return;
    const auto result = controller.pay(selectedOrderId,choice == wxID_YES);
    OnSearchProduct();
    wxString message;
    if (result=="Success") message=L"付款成功，訂單已標記為已付款。";
    else if (result=="Failed") message=L"付款失敗，訂單已取消，保留庫存已釋放。";
    else if (result=="NotAllowed") message=L"目前訂單不允許付款。";
    else message=u(controller.lastError());
    wxMessageBox(message,L"付款結果",wxOK |
        (result=="Success" ? wxICON_INFORMATION : wxICON_WARNING),orderDialog);
}

void BuyerFrame::OnCheckout()
{
    const Order* order=controller.checkout();
    OnSearchProduct();
    refreshCart();
    if (!order) {
        wxMessageBox(u(controller.lastError()),L"結帳失敗",wxOK|wxICON_WARNING,cartDialog);
        return;
    }
    wxMessageBox(wxString::Format(L"訂單 #%d 已成立，合計 NT$ %d。\n目前待付款，庫存已保留。請至「我的訂單」完成付款。",
                order->getOrderId(),order->getTotal()),L"結帳成功",wxOK|wxICON_INFORMATION,cartDialog);

}
