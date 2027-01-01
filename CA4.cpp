// CAP455 CA4 - Mobile Phone Repair Parts Ledger (C++17)
// Build: g++ -std=c++17 -Wall -Wextra -o ledger CA4.cpp
#include <algorithm>
#include <fstream>
#include <iostream>
#include <list>
#include <string>
#include <vector>
using namespace std;

// ===================== LAYER 1: MODEL AND CUSTOM EXCEPTION =====================
class LedgerException : public exception {
    string msg;
public:
    explicit LedgerException(string m) : msg(move(m)) {}
    const char* what() const noexcept override { return msg.c_str(); }
};

struct Part {
    int id = 0;
    string name, brand;
    double price = 0;
    int qty = 0;
    char grade = 'A';

    // Checks every field; throws LedgerException on bad data.
    void validate() const {
        if (id < 1 || id > 999999) throw LedgerException("Id must be 1 to 999999");
        if (name.empty() || brand.empty()) throw LedgerException("Name and brand cannot be empty");
        if (name.find(',') != string::npos || brand.find(',') != string::npos)
            throw LedgerException("Commas are not allowed in text");
        if (price < 0) throw LedgerException("Price cannot be negative");
        if (qty < 0) throw LedgerException("Quantity cannot be negative");
        if (grade != 'A' && grade != 'B' && grade != 'C') throw LedgerException("Grade must be A, B or C");
    }
    void writeCsvRow(ostream& os) const {
        os << id << ',' << name << ',' << brand << ',' << price << ',' << qty << ',' << grade << '\n';
    }
    static Part fromCsv(const string& line) {
        vector<string> f;
        size_t start = 0, comma;
        while ((comma = line.find(',', start)) != string::npos) {   // split at commas
            f.push_back(line.substr(start, comma - start));
            start = comma + 1;
        }
        f.push_back(line.substr(start));
        if (f.size() != 6 || f[5].size() != 1) throw LedgerException("Bad CSV row: " + line);
        Part p;
        try {
            p.id = stoi(f[0]); p.name = f[1]; p.brand = f[2];
            p.price = stod(f[3]); p.qty = stoi(f[4]); p.grade = f[5][0];
        } catch (const exception&) { throw LedgerException("Bad number in CSV row: " + line); }
        p.validate();
        return p;
    }
};

ostream& operator<<(ostream& os, const Part& p) {
    os << left;
    os.width(7);  os << p.id;
    os.width(22); os << p.name;
    os.width(12); os << p.brand;
    os << right << fixed;
    os.precision(2);
    os.width(10); os << p.price;
    os.width(6);  os << p.qty;
    os.width(7);  os << p.grade;
    return os;
}

// Prints the column headings of the part table.
void printHeader() {
    cout << left;
    cout.width(7);  cout << "ID";
    cout.width(22); cout << "Name";
    cout.width(12); cout << "Brand";
    cout << right;
    cout.width(10); cout << "Price";
    cout.width(6);  cout << "Qty";
    cout.width(7);  cout << "Grade";
    cout << '\n' << string(64, '-') << '\n';
}

// ===================== TEMPLATES =====================
// Function template 1: print any container of records.
template <typename C>
void printAll(const C& c) {
    if (c.empty()) { cout << "  (no parts)\n"; return; }
    printHeader();
    for (const auto& x : c) cout << x << '\n';
    cout << "  " << c.size() << " part(s)\n";
}

// Function template 2: read a number safely (cin.fail / clear / ignore).
template <typename T>
T readNumber(const string& prompt) {
    cout << prompt;
    T v{};
    if (!(cin >> v)) {
        bool closed = cin.eof();
        cin.clear();
        cin.ignore(10000, '\n');
        if (closed) throw LedgerException("Input closed");
        throw LedgerException("Please enter a valid number");
    }
    cin.ignore(10000, '\n');
    return v;
}

// Class template 1: undo history built on std::vector (last in, first out).
template <typename T>
class UndoStack {
    vector<T> st;
public:
    void push(const T& t) { st.push_back(t); }
    bool empty() const { return st.empty(); }
    void clear() { st.clear(); }
    T pop() {
        if (st.empty()) throw LedgerException("Nothing to undo");
        T t = st.back();
        st.pop_back();
        return t;
    }
};

// Class template 2: generic repository on std::vector.
template <typename T>
class Repository {
    vector<T> items;
public:
    const vector<T>& all() const { return items; }
    vector<T>& all() { return items; }
    void add(const T& t) { items.push_back(t); }
    template <typename Pred> auto findIf(Pred p) { return find_if(items.begin(), items.end(), p); }
    template <typename Pred> size_t countIf(Pred p) const { return count_if(items.begin(), items.end(), p); }
    template <typename Pred> vector<T> filter(Pred p) const {
        vector<T> out;
        copy_if(items.begin(), items.end(), back_inserter(out), p);
        return out;
    }
    template <typename Cmp> void sortBy(Cmp c) { sort(items.begin(), items.end(), c); }
};

// ===================== LAYER 2: REPOSITORY (STORAGE, CSV, BACKUP, UNDO) =====================
struct Action {                 // one undoable step
    enum Type { Added, Removed, Updated } type;
    Part before, after;
};

class Ledger {
    Repository<Part> repo;
    UndoStack<Action> undoStack;
    list<string> log;            // activity log
    const string file = "parts.csv";

    void writeCsv(const string& path) const {
        ofstream out(path);
        if (!out) throw LedgerException("Cannot write file " + path);
        out << "id,name,brand,price,quantity,grade\n";
        out << fixed;
        out.precision(2);
        for (const auto& p : repo.all()) p.writeCsvRow(out);
    }
    int readCsv(const string& path) {   // returns number of bad rows skipped
        ifstream in(path);
        if (!in) throw LedgerException("Cannot open file " + path);
        Repository<Part> fresh;
        string line;
        int skipped = 0;
        getline(in, line);              // header
        while (getline(in, line)) {
            if (line.empty()) continue;
            try {
                Part p = Part::fromCsv(line);
                auto same = [&](const Part& x) { return x.id == p.id; };
                if (fresh.findIf(same) != fresh.all().end()) throw LedgerException("Duplicate id in file");
                fresh.add(p);
            } catch (const LedgerException& e) { skipped++; cerr << "  [skipped] " << e.what() << '\n'; }
        }
        repo = fresh;
        undoStack.clear();
        return skipped;
    }
public:
    static const int LOW = 5;
    const vector<Part>& parts() const { return repo.all(); }
    const list<string>& history() const { return log; }

    void add(const Part& p) {
        p.validate();
        if (repo.findIf([&](const Part& x) { return x.id == p.id; }) != repo.all().end())
            throw LedgerException("Part id " + to_string(p.id) + " already exists");
        repo.add(p);
        undoStack.push({Action::Added, Part(), p});
        log.push_back("ADD " + to_string(p.id));
    }
    Part find(int id) {
        auto it = repo.findIf([&](const Part& x) { return x.id == id; });
        if (it == repo.all().end()) throw LedgerException("Part id " + to_string(id) + " not found");
        return *it;
    }
    void update(const Part& np) {
        np.validate();
        Part old = find(np.id);
        *repo.findIf([&](const Part& x) { return x.id == np.id; }) = np;
        undoStack.push({Action::Updated, old, np});
        log.push_back("UPDATE " + to_string(np.id));
    }
    void remove(int id) {
        Part old = find(id);
        auto& v = repo.all();
        v.erase(repo.findIf([&](const Part& x) { return x.id == id; }));
        undoStack.push({Action::Removed, old, Part()});
        log.push_back("DELETE " + to_string(id));
    }
    string undo() {
        Action a = undoStack.pop();
        auto& v = repo.all();
        log.push_back("UNDO");
        if (a.type == Action::Added) {
            v.erase(repo.findIf([&](const Part& x) { return x.id == a.after.id; }));
            return "Undid add of id " + to_string(a.after.id);
        }
        if (a.type == Action::Removed) { v.push_back(a.before); return "Restored deleted id " + to_string(a.before.id); }
        *repo.findIf([&](const Part& x) { return x.id == a.before.id; }) = a.before;
        return "Reverted update of id " + to_string(a.before.id);
    }
    void sortBy(int key) {
        if (key == 1) repo.sortBy([](const Part& a, const Part& b) { return a.id < b.id; });
        else if (key == 2) repo.sortBy([](const Part& a, const Part& b) { return a.name < b.name; });
        else if (key == 3) repo.sortBy([](const Part& a, const Part& b) { return a.price < b.price; });
        else if (key == 4) repo.sortBy([](const Part& a, const Part& b) { return a.qty < b.qty; });
        else throw LedgerException("Sort key must be 1 to 4");
    }
    vector<Part> search(string t) const {
        auto low = [](string s) { transform(s.begin(), s.end(), s.begin(), ::tolower); return s; };
        t = low(t);
        return repo.filter([&](const Part& p) { return low(p.name).find(t) != string::npos || low(p.brand).find(t) != string::npos; });
    }
    vector<Part> lowStock() const { return repo.filter([](const Part& p) { return p.qty < LOW; }); }
    size_t countGrade(char g) const { return repo.countIf([g](const Part& p) { return p.grade == g; }); }
    size_t countLow() const { return repo.countIf([](const Part& p) { return p.qty < LOW; }); }
    size_t countZero() const { return repo.countIf([](const Part& p) { return p.qty == 0; }); }
    double totalValue() const { double s = 0; for (const auto& p : repo.all()) s += p.price * p.qty; return s; }

    void save() const { writeCsv(file); }
    void exportCsv() const { writeCsv("export.csv"); }
    int load() { return fileExists(file) ? readCsv(file) : 0; }
    static bool fileExists(const string& path) { return ifstream(path).good(); }
    static string backupName(int n) { return "backup_" + to_string(n) + ".csv"; }
    static int lastBackup() {           // backups are numbered 1, 2, 3 ...
        int n = 0;
        while (fileExists(backupName(n + 1))) n++;
        return n;
    }
    string backup() const {
        string path = backupName(lastBackup() + 1);
        writeCsv(path);
        return path;
    }
    string restoreLatest() {
        int n = lastBackup();
        if (n == 0) throw LedgerException("No backup file found");
        readCsv(backupName(n));
        return backupName(n);
    }
};

// ===================== LAYER 3: APPLICATION (MENU AND INPUT) =====================
string askLine(const string& prompt) {
    cout << prompt;
    string s;
    if (!getline(cin, s)) throw LedgerException("Input closed");
    return s;
}

Part readPart(int fixedId = 0) {
    Part p;
    p.id = fixedId ? fixedId : readNumber<int>("Id (1-999999): ");
    p.name = askLine("Name: ");
    p.brand = askLine("Brand: ");
    p.price = readNumber<double>("Price: ");
    p.qty = readNumber<int>("Quantity: ");
    string g = askLine("Grade (A/B/C): ");
    p.grade = g.empty() ? '?' : (char)toupper(g[0]);
    return p;
}

void showMenu() {
    cout << "\n===== Mobile Phone Repair Parts Ledger =====\n"
            " 1 Add part        2 List all        3 Find by id\n"
            " 4 Search text     5 Update part     6 Delete part\n"
            " 7 Sort list       8 Low stock       9 Statistics\n"
            "10 Export CSV     11 Backup         12 Restore backup\n"
            "13 Undo           14 Activity log    0 Save and exit\n";
}

int main() {
    try {
        Ledger ledger;
        int skipped = ledger.load();
        cout << "Loaded " << ledger.parts().size() << " part(s)" << (skipped ? ", some bad rows skipped" : "") << ".\n";
        while (true) {
            showMenu();
            try {
                switch (readNumber<int>("Choice: ")) {
                    case 1: ledger.add(readPart()); cout << "Part added.\n"; break;
                    case 2: printAll(ledger.parts()); break;
                    case 3: printAll(vector<Part>{ledger.find(readNumber<int>("Id: "))}); break;
                    case 4: printAll(ledger.search(askLine("Search text: "))); break;
                    case 5: {
                        int id = readNumber<int>("Id to update: ");
                        ledger.find(id);
                        cout << "Enter new values.\n";
                        ledger.update(readPart(id));
                        cout << "Part updated.\n";
                        break;
                    }
                    case 6: {
                        int id = readNumber<int>("Id to delete: ");
                        ledger.find(id);
                        if (askLine("Really delete? (y/n): ") == "y") { ledger.remove(id); cout << "Part deleted.\n"; }
                        else cout << "Cancelled.\n";
                        break;
                    }
                    case 7: ledger.sortBy(readNumber<int>("Sort by 1 id, 2 name, 3 price, 4 qty: ")); printAll(ledger.parts()); break;
                    case 8: cout << "Quantity below " << Ledger::LOW << ":\n"; printAll(ledger.lowStock()); break;
                    case 9:
                        cout.precision(2);
                        cout << "Total parts     : " << ledger.parts().size() << '\n'
                             << "Grade A / B / C : " << ledger.countGrade('A') << " / " << ledger.countGrade('B') << " / " << ledger.countGrade('C') << '\n'
                             << "Low stock       : " << ledger.countLow() << '\n'
                             << "Out of stock    : " << ledger.countZero() << '\n'
                             << "Total value     : Rs " << fixed << ledger.totalValue() << '\n';
                        break;
                    case 10: ledger.exportCsv(); cout << "Exported to export.csv\n"; break;
                    case 11: cout << "Backup created: " << ledger.backup() << '\n'; break;
                    case 12: cout << "Restored from " << ledger.restoreLatest() << '\n'; break;
                    case 13: cout << ledger.undo() << '\n'; break;
                    case 14: {
                        int i = 1;
                        for (const auto& s : ledger.history()) cout << i++ << ". " << s << '\n';
                        if (ledger.history().empty()) cout << "  (no activity yet)\n";
                        break;
                    }
                    case 0: ledger.save(); cout << "Saved. Goodbye.\n"; return 0;
                    default: throw LedgerException("Choice must be 0 to 14");
                }
            } catch (const LedgerException& e) {
                if (string(e.what()) == "Input closed") { ledger.save(); return 0; }
                cout << "Error: " << e.what() << '\n';
            }
        }
    } catch (const exception& e) {
        cerr << "Fatal: " << e.what() << '\n';
        return 1;
    }
}
