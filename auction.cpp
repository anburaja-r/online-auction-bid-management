// Online Auction and Bid Management System
// Concepts: vector, user-defined merge sort, lambda expressions (C++17)

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace std;

// ---------------------------------------------------------------
// Exception class for all rule violations
// ---------------------------------------------------------------
class AuctionException : public runtime_error {
public:
    explicit AuctionException(const string& msg) : runtime_error(msg) {}
};

// ---------------------------------------------------------------
// User-defined merge sort (function template, stable, O(n log n)).
// The ordering is supplied by the caller as a lambda expression.
// ---------------------------------------------------------------
template <typename T, typename Compare>
void mergeSort(vector<T>& v, Compare before) {
    if (v.size() < 2) return;
    size_t mid = v.size() / 2;
    vector<T> left(v.begin(), v.begin() + mid);
    vector<T> right(v.begin() + mid, v.end());
    mergeSort(left, before);
    mergeSort(right, before);
    size_t i = 0, j = 0, k = 0;
    while (i < left.size() && j < right.size()) {
        if (before(right[j], left[i])) v[k++] = right[j++];
        else                           v[k++] = left[i++];
    }
    while (i < left.size())  v[k++] = left[i++];
    while (j < right.size()) v[k++] = right[j++];
}

// ---------------------------------------------------------------
// User hierarchy (abstract base class + three derived classes)
// ---------------------------------------------------------------
class User {
protected:
    int id;
    string name;
public:
    User(int i, string n) : id(i), name(move(n)) {}
    virtual ~User() = default;
    int getId() const { return id; }
    const string& getName() const { return name; }
    virtual string role() const = 0;
    virtual void describe() const {
        cout << left << setw(5) << id << setw(10) << name << setw(10) << role();
    }
};

class Bidder : public User {
    double creditLimit;
    int bidsPlaced = 0;
public:
    Bidder(int i, string n, double limit) : User(i, move(n)), creditLimit(limit) {}
    string role() const override { return "Bidder"; }
    double getLimit() const { return creditLimit; }
    int getBidsPlaced() const { return bidsPlaced; }
    void recordBid() { ++bidsPlaced; }
    void describe() const override {
        User::describe();
        cout << "Credit limit: Rs." << fixed << setprecision(0) << creditLimit << "\n";
    }
};

class Seller : public User {
    int itemsListed = 0;
public:
    Seller(int i, string n) : User(i, move(n)) {}
    string role() const override { return "Seller"; }
    void recordListing() { ++itemsListed; }
    int getItemsListed() const { return itemsListed; }
    void describe() const override {
        User::describe();
        cout << "Items listed: " << itemsListed << "\n";
    }
};

class Admin : public User {
public:
    Admin(int i, string n) : User(i, move(n)) {}
    string role() const override { return "Admin"; }
    void describe() const override {
        User::describe();
        cout << "System administrator\n";
    }
};

// ---------------------------------------------------------------
// Bid: one bid placed by one bidder on one item
// ---------------------------------------------------------------
class Bid {
    int seq;            // global order in which bids arrive
    int bidderId;
    string bidderName;
    double amount;
public:
    Bid(int s, int bid, string bn, double a)
        : seq(s), bidderId(bid), bidderName(move(bn)), amount(a) {}
    int getSeq() const { return seq; }
    int getBidderId() const { return bidderId; }
    const string& getBidderName() const { return bidderName; }
    double getAmount() const { return amount; }
};

// ---------------------------------------------------------------
// Item: an auction listing that owns a vector of bids
// ---------------------------------------------------------------
class Item {
    int id;
    string title, category, sellerName;
    double basePrice, increment;
    bool open = true;
    vector<Bid> bids;
public:
    Item(int i, string t, string c, string s, double base, double inc)
        : id(i), title(move(t)), category(move(c)), sellerName(move(s)),
          basePrice(base), increment(inc) {}

    int getId() const { return id; }
    const string& getTitle() const { return title; }
    const string& getCategory() const { return category; }
    const string& getSeller() const { return sellerName; }
    double getBasePrice() const { return basePrice; }
    double getIncrement() const { return increment; }
    bool isOpen() const { return open; }
    const vector<Bid>& getBids() const { return bids; }

    double currentPrice() const {
        if (bids.empty()) return basePrice;
        // lambda comparator inside max_element
        return max_element(bids.begin(), bids.end(),
            [](const Bid& a, const Bid& b) { return a.getAmount() < b.getAmount(); })
            ->getAmount();
    }
    double minimumNextBid() const {
        return bids.empty() ? basePrice : currentPrice() + increment;
    }
    void addBid(const Bid& b) {
        if (!open) throw AuctionException("Auction is closed for this item.");
        if (b.getAmount() < minimumNextBid()) {
            ostringstream os;
            os << "Bid too low. Minimum acceptable bid is Rs." << fixed
               << setprecision(0) << minimumNextBid() << ".";
            throw AuctionException(os.str());
        }
        bids.push_back(b);
    }
    void close() { open = false; }

    // Bid history: highest amount first, earlier bid first on a tie
    vector<Bid> sortedBids() const {
        vector<Bid> copy = bids;
        mergeSort(copy, [](const Bid& a, const Bid& b) {
            if (a.getAmount() != b.getAmount()) return a.getAmount() > b.getAmount();
            return a.getSeq() < b.getSeq();
        });
        return copy;
    }
    const Bid* winningBid() const {
        if (bids.empty()) return nullptr;
        return &*max_element(bids.begin(), bids.end(),
            [](const Bid& a, const Bid& b) { return a.getAmount() < b.getAmount(); });
    }
};

// ---------------------------------------------------------------
// Row used by the bidder leaderboard
// ---------------------------------------------------------------
struct BidderStat {
    string name;
    int bids;
    double total;
    double highest;
};

// ---------------------------------------------------------------
// AuctionSystem: controller that owns every user and item
// ---------------------------------------------------------------
class AuctionSystem {
    vector<unique_ptr<User>> users;
    vector<Item> items;
    int nextSeq = 1;
    int nextItemId = 101;

    User* findUser(int id) {
        auto it = find_if(users.begin(), users.end(),
            [id](const unique_ptr<User>& u) { return u->getId() == id; });
        return it == users.end() ? nullptr : it->get();
    }
    Item* findItem(int id) {
        auto it = find_if(items.begin(), items.end(),
            [id](const Item& i) { return i.getId() == id; });
        return it == items.end() ? nullptr : &*it;
    }
    static void line(char c = '-', int n = 74) { cout << string(n, c) << "\n"; }
    static string money(double v) {
        ostringstream os;
        os << "Rs." << fixed << setprecision(0) << v;
        return os.str();
    }

public:
    AuctionSystem() { seed(); }

    void seed() {
        users.push_back(make_unique<Admin>(1, "Admin"));
        users.push_back(make_unique<Seller>(2, "Kavin"));
        users.push_back(make_unique<Seller>(3, "Meena"));
        users.push_back(make_unique<Bidder>(4, "Ravi", 60000));
        users.push_back(make_unique<Bidder>(5, "Priya", 45000));
        users.push_back(make_unique<Bidder>(6, "Suresh", 30000));
        users.push_back(make_unique<Bidder>(7, "Divya", 20000));
        addItem(2, "Vintage Camera", "Electronics", 5000, 250);
        addItem(2, "Gold Pocket Watch", "Antiques", 8000, 500);
        addItem(2, "Gaming Laptop", "Electronics", 30000, 1000);
        addItem(3, "Oil Painting", "Art", 12000, 500);
        addItem(3, "Classic Book Set", "Books", 1500, 100);
        placeBid(101, 4, 5000);  placeBid(101, 5, 5500);
        placeBid(101, 6, 6000);  placeBid(101, 4, 6500);
        placeBid(102, 5, 8000);  placeBid(102, 7, 9000);
        placeBid(103, 4, 31000); placeBid(103, 5, 33000);
        placeBid(104, 6, 12500);
    }

    void addItem(int sellerId, const string& title, const string& cat,
                 double base, double inc) {
        auto* s = dynamic_cast<Seller*>(findUser(sellerId));
        if (!s) throw AuctionException("Only a registered Seller can list an item.");
        if (base <= 0 || inc <= 0) throw AuctionException("Prices must be positive.");
        items.emplace_back(nextItemId++, title, cat, s->getName(), base, inc);
        s->recordListing();
    }

    void placeBid(int itemId, int bidderId, double amount) {
        auto* b = dynamic_cast<Bidder*>(findUser(bidderId));
        if (!b) throw AuctionException("Only a registered Bidder can place a bid.");
        Item* it = findItem(itemId);
        if (!it) throw AuctionException("No such auction item.");
        if (amount > b->getLimit())
            throw AuctionException("Bid exceeds your credit limit of "
                                   + money(b->getLimit()) + ".");
        it->addBid(Bid(nextSeq++, bidderId, b->getName(), amount));
        b->recordBid();
    }

    void printItemRow(const Item& i) const {
        cout << left << setw(6) << i.getId() << setw(20) << i.getTitle()
             << setw(13) << i.getCategory() << setw(11) << money(i.currentPrice())
             << setw(6) << i.getBids().size() << (i.isOpen() ? "OPEN" : "CLOSED") << "\n";
    }
    static void itemHeader() {
        cout << left << setw(6) << "ID" << setw(20) << "Item" << setw(13) << "Category"
             << setw(11) << "Price" << setw(6) << "Bids" << "Status\n";
        line();
    }

    void listItems() const {
        itemHeader();
        for (const auto& i : items) printItemRow(i);
    }

    void showUsers() const {
        for (const auto& u : users) u->describe();
    }

    void history(int itemId) {
        Item* it = findItem(itemId);
        if (!it) throw AuctionException("No such auction item.");
        cout << "Bid history for " << it->getTitle() << " (merge sorted, highest first)\n";
        line();
        cout << left << setw(6) << "Rank" << setw(12) << "Bidder"
             << setw(12) << "Amount" << "Bid no.\n";
        line();
        int rank = 1;
        for (const Bid& b : it->sortedBids())
            cout << left << setw(6) << rank++ << setw(12) << b.getBidderName()
                 << setw(12) << money(b.getAmount()) << "#" << b.getSeq() << "\n";
        if (it->getBids().empty()) cout << "No bids yet.\n";
    }

    // std::sort with different lambda comparators
    void sortItems(int mode) {
        vector<Item> copy = items;
        switch (mode) {
            case 1: sort(copy.begin(), copy.end(), [](const Item& a, const Item& b) {
                        return a.currentPrice() < b.currentPrice(); });
                    cout << "Sorted by current price (low to high)\n"; break;
            case 2: sort(copy.begin(), copy.end(), [](const Item& a, const Item& b) {
                        return a.currentPrice() > b.currentPrice(); });
                    cout << "Sorted by current price (high to low)\n"; break;
            case 3: sort(copy.begin(), copy.end(), [](const Item& a, const Item& b) {
                        return a.getTitle() < b.getTitle(); });
                    cout << "Sorted by title (A to Z)\n"; break;
            case 4: sort(copy.begin(), copy.end(), [](const Item& a, const Item& b) {
                        return a.getBids().size() > b.getBids().size(); });
                    cout << "Sorted by number of bids (most popular first)\n"; break;
            default: throw AuctionException("Invalid sort option.");
        }
        itemHeader();
        for (const auto& i : copy) printItemRow(i);
    }

    void searchCategory(const string& cat) {
        vector<Item> found;
        copy_if(items.begin(), items.end(), back_inserter(found),
            [&cat](const Item& i) { return i.getCategory() == cat; });
        if (found.empty()) {
            cout << "No items found in category '" << cat << "'.\n";
            return;
        }
        itemHeader();
        for (const auto& i : found) printItemRow(i);
    }

    void leaderboard() {
        vector<BidderStat> stats;
        for (const auto& u : users) {
            auto* b = dynamic_cast<Bidder*>(u.get());
            if (!b) continue;
            BidderStat s{b->getName(), 0, 0, 0};
            for (const auto& it : items)
                for (const auto& bid : it.getBids())
                    if (bid.getBidderId() == b->getId()) {
                        ++s.bids; s.total += bid.getAmount();
                        s.highest = max(s.highest, bid.getAmount());
                    }
            stats.push_back(s);
        }
        mergeSort(stats, [](const BidderStat& a, const BidderStat& b) {
            if (a.total != b.total) return a.total > b.total;
            return a.name < b.name;
        });
        cout << "Bidder leaderboard (merge sort by total amount bid)\n";
        line();
        cout << left << setw(6) << "Rank" << setw(12) << "Bidder" << setw(7) << "Bids"
             << setw(14) << "Total bid" << "Highest bid\n";
        line();
        int r = 1;
        for (const auto& s : stats)
            cout << left << setw(6) << r++ << setw(12) << s.name << setw(7) << s.bids
                 << setw(14) << money(s.total) << money(s.highest) << "\n";
    }

    void closeAuction(int itemId) {
        Item* it = findItem(itemId);
        if (!it) throw AuctionException("No such auction item.");
        if (!it->isOpen()) throw AuctionException("Auction is already closed.");
        it->close();
        const Bid* w = it->winningBid();
        if (w) cout << "Auction closed. Winner of " << it->getTitle() << ": "
                    << w->getBidderName() << " with " << money(w->getAmount()) << ".\n";
        else   cout << "Auction closed. No bids were placed on " << it->getTitle() << ".\n";
    }

    void statistics() const {
        int open = count_if(items.begin(), items.end(),
            [](const Item& i) { return i.isOpen(); });
        int totalBids = accumulate(items.begin(), items.end(), 0,
            [](int s, const Item& i) { return s + (int)i.getBids().size(); });
        double value = accumulate(items.begin(), items.end(), 0.0,
            [](double s, const Item& i) { return s + i.currentPrice(); });
        auto best = max_element(items.begin(), items.end(),
            [](const Item& a, const Item& b) {
                return a.currentPrice() < b.currentPrice(); });
        cout << "System statistics\n"; line();
        cout << "Registered users      : " << users.size() << "\n"
             << "Total items listed    : " << items.size() << "\n"
             << "Open auctions         : " << open << "\n"
             << "Closed auctions       : " << items.size() - open << "\n"
             << "Total bids placed     : " << totalBids << "\n"
             << "Combined current value: " << money(value) << "\n";
        if (best != items.end())
            cout << "Highest priced item   : " << best->getTitle() << " ("
                 << money(best->currentPrice()) << ")\n";
    }

    void saveReport(const string& file) const {
        ofstream out(file);
        if (!out) throw AuctionException("Could not open report file.");
        out << "id|title|category|seller|price|bids|status\n";
        for (const auto& i : items)
            out << i.getId() << "|" << i.getTitle() << "|" << i.getCategory() << "|"
                << i.getSeller() << "|" << i.currentPrice() << "|" << i.getBids().size()
                << "|" << (i.isOpen() ? "OPEN" : "CLOSED") << "\n";
        cout << "Report saved to " << file << "\n";
    }
};

// ---------------------------------------------------------------
// Console helpers and main menu
// ---------------------------------------------------------------
static int readInt(const string& prompt) {
    int v;
    cout << prompt;
    while (!(cin >> v)) {
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        cout << "Invalid number, try again: ";
    }
    cin.ignore(numeric_limits<streamsize>::max(), '\n');
    return v;
}
static double readDouble(const string& prompt) {
    double v;
    cout << prompt;
    while (!(cin >> v)) {
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        cout << "Invalid number, try again: ";
    }
    cin.ignore(numeric_limits<streamsize>::max(), '\n');
    return v;
}
static string readLine(const string& prompt) {
    string s;
    cout << prompt;
    getline(cin, s);
    return s;
}

static void menu() {
    cout << "\n========== ONLINE AUCTION AND BID MANAGEMENT ==========\n"
         << " 1. View all auctions          6. Search by category\n"
         << " 2. List a new item (Seller)   7. Bidder leaderboard\n"
         << " 3. Place a bid (Bidder)       8. Close auction / winner\n"
         << " 4. Bid history of an item     9. Statistics (Admin)\n"
         << " 5. Sort auctions             10. Save report to file\n"
         << "11. View users                 0. Exit\n"
         << "=======================================================\n";
}

int main() {
    AuctionSystem sys;
    int choice;
    do {
        menu();
        choice = readInt("Enter your choice: ");
        try {
            switch (choice) {
                case 1: sys.listItems(); break;
                case 2: {
                    int sid = readInt("Seller id: ");
                    string t = readLine("Item title: ");
                    string c = readLine("Category: ");
                    double b = readDouble("Base price: ");
                    double inc = readDouble("Minimum increment: ");
                    sys.addItem(sid, t, c, b, inc);
                    cout << "Item listed successfully.\n";
                    break;
                }
                case 3: {
                    int iid = readInt("Item id: ");
                    int bid = readInt("Bidder id: ");
                    double amt = readDouble("Bid amount: ");
                    sys.placeBid(iid, bid, amt);
                    cout << "Bid accepted.\n";
                    break;
                }
                case 4: sys.history(readInt("Item id: ")); break;
                case 5: {
                    cout << "1.Price low-high 2.Price high-low 3.Title A-Z 4.Most bids\n";
                    sys.sortItems(readInt("Sort option: "));
                    break;
                }
                case 6: sys.searchCategory(readLine("Category: ")); break;
                case 7: sys.leaderboard(); break;
                case 8: sys.closeAuction(readInt("Item id: ")); break;
                case 9: sys.statistics(); break;
                case 10: sys.saveReport("auction_report.txt"); break;
                case 11: sys.showUsers(); break;
                case 0: cout << "Thank you for using the system.\n"; break;
                default: cout << "Invalid choice.\n";
            }
        } catch (const AuctionException& e) {
            cout << "Error: " << e.what() << "\n";
        }
    } while (choice != 0);
    return 0;
}
