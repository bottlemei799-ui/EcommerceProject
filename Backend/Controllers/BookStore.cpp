#include "Backend/Controllers/BookStore.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cstdlib>
#include <algorithm>
#ifdef _WIN32
#include <windows.h>
#endif

namespace bookstore {
    namespace fs = std::filesystem;
    fs::path orderFolder()
    {
#ifdef _WIN32
        wchar_t path[32768] = {};
        const DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA",path,32768);
        if (!len || len >= 32768) return {};
        return fs::path(path) / "EcommerceProject" / "Orders";
#else
        const char* dir = std::getenv("LOCALAPPDATA");
        return dir ? fs::path(dir) / "EcommerceProject" / "Orders" : fs::path{};
#endif
    }

    // 單一訂單使用獨立檔案；先寫暫存檔，再以重新命名完成提交。
    bool writeOrder(const Order& o, bool replacing)
    {
        auto folder = orderFolder();
        if (folder.empty()) return false;
        fs::create_directories(folder);
        auto file = folder / (std::to_string(o.orderId)+".order");
        if (fs::exists(file) != replacing) return false;
        auto tmp = file;
        tmp += ".tmp";
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out << o.orderId << ' ' << o.buyerId << ' ' << o.createdAt << ' ' << o.seller
            << ' ' << o.getStatus() << ' ' << o.getItems().size() << ' ' << o.getTotal() << '\n';
        for (const auto& line : o.getItems())
            out << line.productId << ' ' << line.quantity << ' ' << line.unitPrice
                << ' ' << std::quoted(line.productNameSnapshot) << '\n';
        if (o.payment) {
            const auto& p = *o.payment;
            out << "PAY " << p.paymentId << ' ' << p.amount << ' ' << p.paymentMethod
                << ' ' << p.status << ' ' << std::quoted(p.transactionId) << ' ' << p.paidAt << '\n';
        }
        if (o.shipment) {
            const auto& t = *o.shipment;
            out << "SHIP " << t.shipmentId << ' ' << t.trackingNumber << ' '
                << t.createdAt << ' ' << t.shippedAt << '\n';
        }
        out.close();
        if (!out) return false;
#ifdef _WIN32
        return MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_WRITE_THROUGH |
                           (replacing ? MOVEFILE_REPLACE_EXISTING : 0)) != 0;
#else
        fs::rename(tmp,file);
#endif
        return true;
    }
}


namespace bookstore {
WriteLock::WriteLock()
{
#ifdef _WIN32
    handle = CreateMutexW(nullptr,FALSE,L"Local\\EcommerceProject_Checkout_4");
    acquired = handle && GetLastError() != ERROR_ALREADY_EXISTS;
#else
    acquired = true;
#endif
}
WriteLock::~WriteLock()
{
#ifdef _WIN32
    if (handle) CloseHandle(handle);
#endif
}

static fs::path inventoryFile(int id)
{
    return orderFolder().parent_path() / "Inventory" / (std::to_string(id)+".stock");
}

bool saveProduct(const Product& book)
{
    long long base = static_cast<long long>(book.stock()) + book.sold();
    if (base > 1000000000 || orderFolder().empty()) return false;
    auto file = inventoryFile(book.getProductId());
    fs::create_directories(file.parent_path());
    auto tmp = file;
    tmp += ".tmp";
    std::ofstream out(tmp);
    out << base << ' ' << book.listed() << '\n';
    out.close();
    if (!out) return false;
#ifdef _WIN32
    return MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING) != 0;
#else
    fs::rename(tmp,file);
    return true;
#endif
}

bool load(std::vector<Product>& catalog, std::vector<Order>& orders,
          int& nextId, std::string& error, int buyerId, const std::string& storeKey)
{
    // 固定商店代碼與顯示名稱分離，舊訂單仍由原店家管理。
    std::string names[2] = {"山海書屋", "拾光書店"};
    auto dir = orderFolder();
    if (!dir.empty()) {
        std::ifstream accounts(dir.parent_path() / "accounts.tsv",std::ios::binary);
        std::string row;
        int index=0;
        while (index<2 && std::getline(accounts,row)) {
            if (row.rfind("Seller\t",0)!=0) continue;
            std::istringstream fields(row);
            std::string value;
            for (int i=0;i<5;++i) std::getline(fields,value,'\t');
            if (!value.empty()) names[index]=value;
            ++index;
        }
    }
    if (names[0]==names[1]) { names[0]+=" ①"; names[1]+=" ②"; }
    const Seller shop("demo_books", "", names[0], "", "");
    const Seller second("books_2", "", names[1], "", "");
    catalog = {
        {101,"海霧郵局",360,8,"文學小說|林映澄|收到一封十年前寄出的信後，郵差決定沿著海岸線，找回地圖上消失的漁村。",shop},
        {102,"時間的刻度",420,6,"自然科普|江序|從日晷到原子鐘，追問我們如何測量時間，以及兩地的時鐘為何會走得不一樣。",shop},
        {103,"選擇的邊界",320,10,"哲學思考|周知言|如果一切都有原因，人還能自由選擇嗎？從生活中的兩難情境讀懂自由意志。",second},
        {104,"演算法散步",550,4,"電腦資訊|陳立行|用公車路線、排隊與拼圖練習圖論、搜尋與動態規劃，附 C++ 範例。",second},
        {105,"雨停之前",290,3,"文學小說|林映澄|一間老照相館即將歇業，三位素未謀面的客人卻在同一天來取同一卷底片。",shop},
        {106,"山海之間",380,5,"生活旅行|方予青|搭乘慢車穿過東部小鎮，沿著舊鐵道走進市場、港口與山間的聚落。",shop},
        {107,"星光的旅程",460,0,"自然科普|江序|跟著一束星光從恆星內部抵達望遠鏡，從光譜認識遙遠的宇宙。",second},
        {108,"日常的提問",340,9,"哲學思考|葉子安|承諾為什麼值得遵守？以十二段短篇對話，討論正義、責任和幸福。",second},
        {109,"指標與記憶體",490,7,"電腦資訊|陳立行|透過記憶體示意圖理解 C 語言的指標、陣列、字串與動態配置。",shop},
        {110,"巷口的餐桌",350,6,"生活旅行|方予青|從早餐攤到深夜麵店，用十家小店的故事認識城市裡的人情與風味。",shop},
        {111,"月台上的夏天",310,2,"文學小說|許南風|末班列車駛離後，一本失物招領簿讓兩位老朋友重新相遇。",second},
        {112,"機器如何學習",520,8,"電腦資訊|沈一禾|先用簡單資料訓練分類器，再以 Python 探索決策樹、神經網路與 AI 的限制。",second},
        {114,"潮聲標本室",390,12,"自然科普|施羽|走進潮間帶，從貝殼的螺旋和潮池的溫度認識海岸生態。",shop},
        {115,"午夜圖書館員",330,7,"文學小說|吳映秋|閉館後的還書箱總會出現一本空白日記，直到一位夜班館員決定寫下自己的故事。",shop},
        {116,"真理與懷疑",400,6,"哲學思考|周知言|透過錯覺與思想實驗，討論感官經驗如何成為可靠的知識。",second},
        {117,"島嶼慢行",370,11,"生活旅行|徐念安|一段環島步行的旅程，記錄小鎮的老街、港口與沿途相遇的人。",second},
        {118,"資料結構手記",580,10,"電腦資訊|張雨辰|從堆疊與佇列到平衡樹與圖，用 C++ 實作常見資料結構。",shop},
        {119,"森林裡的訊息",450,8,"自然科普|蘇一山|從葉片與根系出發，觀察植物如何回應光線、乾旱與鄰近的競爭者。",shop},
        {120,"美感的理由",310,5,"哲學思考|葉子安|為什麼同一首曲子能帶來不同感受？從音樂、繪畫與日常物品探索美學。",second},
        {121,"一人份的廚房",360,9,"生活旅行|楊心禾|以四季食材安排一週家常菜，收錄市場採買、備料與料理的生活筆記。",second},
        {122,"風從北窗來",300,3,"文學小說|江小南|一張租屋廣告，讓三代房客在同一棟老公寓重逢。",shop},
        {123,"河岸放映室",370,10,"文學小說|楊采光|露天電影開演前，少年尋找一卷在洪水中失蹤的膠片。",shop},
        {124,"沒有地址的信",440,6,"文學小說|李默|山區小學收到一封來自未來的信，班上每個人都寫了回覆。",second},
        {125,"候鳥的房間",510,13,"文學小說|張一秋|兩位輪流居住在海島的研究員，透過一本筆記交換秘密。",second},
        {126,"藍色修車行",320,9,"文學小說|許南風|修車行即將拆除，老師傅帶著女兒找回第一輛自行車。",shop},
        {127,"白晝列車",390,5,"文學小說|羅時雨|一段橫越群山的旅程，串起六名陌生乘客的人生。",shop},
        {128,"雲的觀測日記",460,12,"自然科普|唐晴|從雲形、風向與濕度，讀懂天空的變化。",second},
        {129,"微小的宇宙",530,8,"自然科普|許青|跟著顯微鏡探索一滴池水裡的生命。",second},
        {130,"石頭記得的事",340,4,"自然科普|施羽|從河床到海岸，尋找岩石留下的地質線索。",shop},
        {131,"光與色彩",410,11,"自然科普|江序|用日常的彩虹和倒影解說折射與干涉。",shop},
        {132,"數學在自然中",480,7,"自然科普|林青原|從螺旋與對稱出發，探索生物的生長規律。",second},
        {133,"月球旅行指南",550,3,"自然科普|林海星|沿著撞擊坑與月海，回看月球的形成歷史。",second},
        {134,"我是誰的我",360,10,"哲學思考|葉子安|如果記憶可以移植，人的身分如何延續？",shop},
        {135,"邏輯的練習",430,6,"哲學思考|趙真|透過日常對話辨認前提、推論與謬誤。",shop},
        {136,"荒謬與意義",500,13,"哲學思考|陳硯|從文學和存在主義出發，思考人生的意義。",second},
        {137,"正義的代價",310,9,"哲學思考|周知言|以資源分配難題探問公平與效率。",second},
        {138,"機器會思考嗎",380,5,"哲學思考|張恩|人工智慧能否理解語言？從心靈哲學討論意識。",shop},
        {139,"幸福的尺度",450,12,"哲學思考|周然|比較古希臘哲學家對美好人生的不同主張。",shop},
        {140,"資料庫設計入門",520,8,"電腦資訊|張雨辰|用線上書局案例學習 SQL、資料表關聯與交易。",second},
        {141,"從零開始學 Python",330,4,"電腦資訊|沈一禾|以檔案整理與文字統計練習函式、迴圈和容器。",second},
        {142,"物件導向與 UML",400,11,"電腦資訊|林宥民|從使用案例、類別圖到循序圖，逐步完成需求分析。",shop},
        {143,"網路封包的一天",470,7,"電腦資訊|朱晨|從網域查詢到網頁傳輸，追蹤封包的旅程。",shop},
        {144,"作業系統筆記",540,3,"電腦資訊|胡遠|從行程排程到虛擬記憶體，拆解作業系統的資源管理。",second},
        {145,"離散數學入門",350,10,"電腦資訊|陳立行|用集合、關係與圖論建立程式設計的數學基礎。",second},
        {146,"城市散步地圖",420,6,"生活旅行|徐念安|走訪老城巷弄，欣賞騎樓與街角建築。",shop},
        {147,"茶席小日子",490,13,"生活旅行|楊心禾|透過季節與產區認識茶葉的香氣。",shop},
        {148,"騎車去看海",300,9,"生活旅行|方予青|沿海岸公路記錄漁村的清晨與黃昏。",second},
        {149,"週末小花園",370,5,"生活旅行|唐晴|在陽台種植香草，學習日照、澆水與換盆。",second},
        {150,"山城住一晚",440,12,"生活旅行|徐念安|從公車站出發，在山城探索在地小吃與步道。",shop},
        {151,"四季的市場",510,8,"生活旅行|楊心禾|走進傳統市場，跟著攤販認識當季食材。",second},
    };
    error = "無法讀取書籍或訂單，請檢查本機 Inventory 和 Orders 資料夾。";
    try {
        auto folder = orderFolder();
        if (folder.empty()) return false;

        auto staged = catalog;
        // 先套用含歷史銷量的基準量，再重播訂單，最後才套用下架狀態。
        std::vector<int> hidden;
        for (auto& book : staged) {
            auto file = inventoryFile(book.getProductId());
            if (!fs::exists(file)) continue;
            std::ifstream input(file);
            int base, listed;
            if (!(input >> base >> listed) || base < 0 || base > 1000000000 ||
                (listed != 0 && listed != 1)) return false;
            input >> std::ws;
            if (!input.eof()) return false;
            book.updateStock(base);
            if (!listed) hidden.push_back(book.getProductId());
        }
        std::vector<Order> mine;
        int next = 1001;
        if (fs::exists(folder)) for (const auto& entry : fs::directory_iterator(folder)) {
            if (entry.path().extension() != ".order") continue;
            std::ifstream in(entry.path(), std::ios::binary);
            int id, owner, count, total;
            long long timestamp;
            std::string store, status;
            if (!(in >> id >> owner >> timestamp >> store >> status >> count >> total)
                || id < 1001 || id > 2000000000 || owner <= 0 || (status != "PendingPayment" && status != "Paid" && status != "Cancelled" && status != "Shipped")
                || count < 1 || count > 50 || entry.path().stem() != fs::path(std::to_string(id))) return false;
            Order order(id,owner,store,timestamp);
            for (int i=0;i<count;++i) {
                OrderItem line{};
                if (!(in >> line.productId >> line.quantity >> line.unitPrice >> std::quoted(line.productNameSnapshot))
                    || line.unitPrice < 1 || line.unitPrice > 1000000) return false;
                auto book = std::find_if(staged.begin(),staged.end(),[&](const Product& p){
                    return p.getProductId()==line.productId;
                });
                if (book==staged.end() || (store!="demo_books" && book->getSeller().getUsername()!=store) ||
                    line.quantity < 1 || line.quantity > 100 || line.unitPrice > 100000) return false;
                if (status != "Cancelled" && !book->reserveStock(line.quantity)) return false;
                if ((status == "Paid" || status == "Shipped") && !book->deductReservedStock(line.quantity)) return false;
                order.addItem(line);
            }
            if (status != "PendingPayment") {
                PaymentRecord p{};
                std::string tag;
                if (!(in >> tag >> p.paymentId >> p.amount >> p.paymentMethod >> p.status
                         >> std::quoted(p.transactionId) >> p.paidAt)
                    || tag != "PAY" || p.paymentId != id || p.amount != total
                    || p.paymentMethod != "Simulation") return false;
                if ((status == "Paid" || status == "Shipped")) {
                    if (p.status != "Success" || p.paidAt <= 0 ||
                        p.transactionId != "SIM-" + std::to_string(id)) return false;
                    order.markPaid();
                } else {
                    if (p.status != "Failed" || p.paidAt || !p.transactionId.empty()) return false;
                    order.cancel();
                }
                order.payment = p;
            }
            if (status == "Shipped") {
                Shipment t(order);
                std::string tag;
                if (!(in >> tag >> t.shipmentId >> t.trackingNumber >> t.createdAt >> t.shippedAt)
                    || tag != "SHIP" || t.shipmentId != id || t.createdAt <= 0 || t.shippedAt <= 0 ||
                    t.trackingNumber != "SHIP-" + std::to_string(id)) return false;
                t.status = "Shipped";
                order.shipment = t;
                order.markShipped();
            }
            in >> std::ws;
            if (!in.eof() || order.calculateTotal()!=total) return false;
            if (id >= next) next=id+1;
            if ((!storeKey.empty() && store == storeKey) || owner == buyerId) mine.push_back(order);
        }
        std::sort(mine.begin(),mine.end(),[](const Order& a,const Order& b){return a.orderId<b.orderId;});
        for (auto& book : staged) {
            if (book.stock() > 100) return false;
            if (std::find(hidden.begin(),hidden.end(),book.getProductId()) != hidden.end()) book.unlist();
        }
        if (!storeKey.empty()) std::erase_if(staged,[&](const Product& p) {
            return p.getSeller().getUsername()!=storeKey;
        });
        catalog.swap(staged);
        orders.swap(mine);
        nextId=next;
        error.clear();
        return true;
    } catch (const fs::filesystem_error&) { return false; }
}

}
