#include <iostream>
#include <fstream>
#include <string>
using namespace std;

class Part {
protected:
    int id, qty;
    string name;
    float price;
public:
    static int cnt;
    Part() { id = 0; qty = 0; price = 0; cnt++; }
    virtual ~Part() { cnt--; }
    virtual void input(istream &in) {
        cout << "Enter id: ";
        in >> id;
        while (id <= 0) { cout << "Id must be positive: "; in >> id; }
        cout << "Enter name: ";
        in.ignore();
        getline(in, name);
        cout << "Enter price: ";
        in >> price;
        while (price <= 0) { cout << "Price must be above 0: "; in >> price; }
        cout << "Enter quantity: ";
        in >> qty;
        while (qty < 0) { cout << "Quantity cannot be negative: "; in >> qty; }
    }
    virtual void print(ostream &o) { o << id << "\t" << name << "\t" << price << "\t" << qty; }
    virtual void display() { cout << *this << endl; }
    virtual void update() {
        cout << "Enter new price and quantity: ";
        cin >> price >> qty;
        while (price <= 0 || qty < 0) { cout << "Price > 0 and qty >= 0, enter again: "; cin >> price >> qty; }
    }
    bool operator==(Part &p) { return id == p.id; }
    bool operator<(Part &p) { return price * qty < p.price * p.qty; }
    Part &operator++() { qty++; return *this; }
    operator int() { return id; }
    friend ostream &operator<<(ostream &o, Part &p) { p.print(o); return o; }
    friend istream &operator>>(istream &in, Part &p) { p.input(in); return in; }
};
int Part::cnt = 0;

class Screen : public Part {
    float size;
public:
    Screen() { size = 0; }
    void input(istream &in) {
        Part::input(in);
        cout << "Enter screen size (inch): ";
        in >> size;
    }
    void print(ostream &o) { Part::print(o); o << "\tScreen " << size << " inch"; }
    void update() { Part::update(); cout << "Enter new size: "; cin >> size; }
};

class Battery : public Part {
    int mah;
public:
    Battery() { mah = 0; }
    void input(istream &in) {
        Part::input(in);
        cout << "Enter battery mAh: ";
        in >> mah;
    }
    void print(ostream &o) { Part::print(o); o << "\tBattery " << mah << " mAh"; }
    void update() { Part::update(); cout << "Enter new mAh: "; cin >> mah; }
};

Part *list[20];
int n = 0;
int findPos(int id) {
    int i, pos = -1;
    for (i = 0; i < n; i++) {
        if ((int)*list[i] == id) pos = i;
    }
    return pos;
}
int sure(string msg) {
    char ch;
    cout << msg << " (y/n): ";
    cin >> ch;
    return (ch == 'y' || ch == 'Y');
}
void addPart(int type) {
    int i, flag = 0;
    Part *p;
    if (n == 20) {
        cout << "List is full" << endl;
    } else {
        if (type == 1) p = new Screen;
        else p = new Battery;
        cin >> *p;
        for (i = 0; i < n; i++) {
            if (*list[i] == *p) flag = 1;
        }
        if (flag == 1) {
            cout << "Error: this id already exists" << endl;
            delete p;
        } else {
            list[n] = p;
            n++;
            cout << "Part added" << endl;
        }
    }
}
void changePart(int mode) {
    int id, pos, i;
    cout << "Enter id: ";
    cin >> id;
    pos = findPos(id);
    if (pos == -1) {
        cout << "Part not found" << endl;
    } else if (mode == 0 || mode == 3) {
        if (mode == 3) ++*list[pos];
        list[pos]->display();
    } else if (mode == 1) {
        list[pos]->display();
        if (sure("Update this part?")) {
            list[pos]->update();
            cout << "Part updated" << endl;
        } else cout << "Update cancelled" << endl;
    } else {
        list[pos]->display();
        if (sure("Delete this part?")) {
            delete list[pos];
            for (i = pos; i < n - 1; i++) list[i] = list[i + 1];
            n--;
            cout << "Part deleted" << endl;
        } else cout << "Delete cancelled" << endl;
    }
}
void showAll(int mode) {
    int i, low = 0;
    if (n == 0) {
        cout << "No records to show" << endl;
    } else if (mode == 1) {
        cout << "ID\tName\tPrice\tQty\tExtra" << endl;
        for (i = 0; i < n; i++) list[i]->display();
    } else {
        for (i = 1; i < n; i++) {
            if (*list[i] < *list[low]) low = i;
        }
        cout << "Lowest stock value:" << endl;
        list[low]->display();
    }
}
// small save of all parts to a text file
void save() {
    ofstream file("./data/parts.txt");
    for (int i = 0; i < n; i++) file << *list[i] << endl;
}

int main() {
    int choice, i;
    do {
        cout << "\n--- Repair Parts Ledger (parts: " << Part::cnt << ") ---" << endl;
        cout << "1. Add Screen\n2. Add Battery\n3. Display all\n4. Search by id" << endl;
        cout << "5. Update part\n6. Delete part\n7. Lowest stock value\n8. Add 1 to stock\n9. Exit" << endl;
        cout << "Enter choice: ";
        cin >> choice;
        switch (choice) {
        case 1: addPart(1); break;
        case 2: addPart(2); break;
        case 3: showAll(1); break;
        case 4: changePart(0); break;
        case 5: changePart(1); break;
        case 6: changePart(2); break;
        case 7: showAll(2); break;
        case 8: changePart(3); break;
        case 9: cout << "Bye" << endl; break;
        default: cout << "Wrong choice, try again" << endl;
        }
    } while (choice != 9);
    save();
    for (i = 0; i < n; i++) delete list[i];
    return 0;
}