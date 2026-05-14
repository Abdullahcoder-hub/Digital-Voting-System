#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <iomanip>
#include <ctime>
#include <limits>
#include <cctype>

using namespace std;

const string USERS_FILE      = "users.dat";
const string VOTES_FILE      = "votes.dat";
const string NOMINEES_FILE   = "nominees.dat";
const string ADMIN_USERNAME  = "admin";
const string ADMIN_PASSWORD  = "Admin@1234";
const string RESULT_FILE = "result_status.dat";
struct User {
    string username;
    string password;      // stored as plain text (demo; hash in production)
    string fullName;
    string cnic;          // format: XXXXX-XXXXXXX-X
    string dob;
    string city;
    bool   hasVoted;
    string votedFor;      // nominee ID
    string registeredAt;
};

struct Nominee {
    string id;
    string name;
    string partyName;
    string partySlogan;
    string symbol;        // text symbol / emoji
    int    voteCount;
    bool   active;
};

void clearScreen() {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

void pause() {
    cout << "\n  Press Enter to continue...";
    cin.get();
}

string currentTimestamp() {
    time_t now = time(nullptr);
    char buf[30];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", localtime(&now));
    return string(buf);
}

void printLine(char ch = '=', int len = 60) {
    cout << "  " << string(len, ch) << "\n";
}

void printHeader(const string& title) {
    clearScreen();
    printLine('=');
    cout << "  " << string(60, ' ') << "\n";
    int pad = (60 - (int)title.size()) / 2;
    cout << "  " << string(pad, ' ') << title << "\n";
    cout << "  " << string(60, ' ') << "\n";
    printLine('=');
    cout << "\n";
}

string trim(const string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    size_t end   = s.find_last_not_of(" \t\r\n");
    if (start == string::npos) return "";
    return s.substr(start, end - start + 1);
}

// Mask password input (portable)
string getPassword(const string& prompt) {
    cout << prompt;
    string pass;
    char ch;
    while ((ch = cin.get()) != '\n' && ch != '\r') {
        if (ch == '\b' || ch == 127) {
            if (!pass.empty()) {
                pass.pop_back();
                cout << "\b \b";
            }
        } else {
            pass += ch;
            cout << '*';
        }
    }
    cout << "\n";
    return pass;
}

// CNIC validator: XXXXX-XXXXXXX-X
bool isValidCNIC(const string& cnic) {
    if (cnic.size() != 15) return false;
    for (int i = 0; i < 15; i++) {
        if (i == 5 || i == 13) {
            if (cnic[i] != '-') return false;
        } else {
            if (!isdigit(cnic[i])) return false;
        }
    }
    return true;
}

string toLower(string s) {
    transform(s.begin(), s.end(), s.begin(), ::tolower);
    return s;
}

int calculateAge(const string& dob) {
    // Expect exactly DD-MM-YYYY (10 chars)
    if (dob.size() != 10) return -1;
    if (dob[2] != '-' || dob[5] != '-') return -1;
    // All remaining characters must be digits
    for (int i = 0; i < 10; i++) {
        if (i == 2 || i == 5) continue;
        if (!isdigit(dob[i])) return -1;
    }

    int dd   = stoi(dob.substr(0, 2));
    int mm   = stoi(dob.substr(3, 2));
    int yyyy = stoi(dob.substr(6, 4));

    // Basic sanity on ranges
    if (dd < 1 || dd > 31 || mm < 1 || mm > 12 || yyyy < 1900) return -1;

    // Get current date
    time_t now = time(nullptr);
    tm* today  = localtime(&now);
    int curYear  = today->tm_year + 1900;
    int curMonth = today->tm_mon  + 1;
    int curDay   = today->tm_mday;

    int age = curYear - yyyy;
    // Subtract 1 if birthday hasn't occurred yet this year
    if (curMonth < mm || (curMonth == mm && curDay < dd)) age--;

    return age;
}

// Encode/decode CSV special chars (simple escape)
string csvEncode(const string& s) {
    string out;
    for (char c : s) {
        if (c == '|') out += "\\pipe";
        else if (c == '\n') out += "\\n";
        else out += c;
    }
    return out;
}
string csvDecode(const string& s) {
    string out;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 4 < s.size() && s.substr(i,5) == "\\pipe") {
            out += '|'; i += 4;
        } else if (s[i] == '\\' && i + 1 < s.size() && s[i+1] == 'n') {
            out += '\n'; i++;
        } else {
            out += s[i];
        }
    }
    return out;
}
vector<User> loadUsers() {
    vector<User> users;
    ifstream f(USERS_FILE);
    if (!f) return users;
    string line;
    while (getline(f, line)) {
        if (line.empty()) continue;
        stringstream ss(line);
        string tok;
        User u;
        auto next = [&]() -> string {
            getline(ss, tok, '|');
            return csvDecode(tok);
        };
        u.username     = next();
        u.password     = next();
        u.fullName     = next();
        u.cnic         = next();
        u.dob          = next();
        u.city         = next();
        u.hasVoted     = (next() == "1");
        u.votedFor     = next();
        u.registeredAt = next();
        users.push_back(u);
    }
    return users;
}

void saveUsers(const vector<User>& users) {
    ofstream f(USERS_FILE);
    for (auto& u : users) {
        f << csvEncode(u.username)     << '|'
          << csvEncode(u.password)     << '|'
          << csvEncode(u.fullName)     << '|'
          << csvEncode(u.cnic)         << '|'
          << csvEncode(u.dob)          << '|'
          << csvEncode(u.city)         << '|'
          << (u.hasVoted ? "1" : "0") << '|'
          << csvEncode(u.votedFor)     << '|'
          << csvEncode(u.registeredAt) << "\n";
    }
}

vector<Nominee> loadNominees() {
    vector<Nominee> nominees;
    ifstream f(NOMINEES_FILE);
    if (!f) return nominees;
    string line;
    while (getline(f, line)) {
        if (line.empty()) continue;
        stringstream ss(line);
        string tok;
        Nominee n;
        auto next = [&]() -> string {
            getline(ss, tok, '|');
            return csvDecode(tok);
        };
        n.id          = next();
        n.name        = next();
        n.partyName   = next();
        n.partySlogan = next();
        n.symbol      = next();
        n.voteCount   = stoi(next());
        n.active      = (next() == "1");
        nominees.push_back(n);
    }
    return nominees;
}

void saveNominees(const vector<Nominee>& nominees) {
    ofstream f(NOMINEES_FILE);
    for (auto& n : nominees) {
        f << csvEncode(n.id)          << '|'
          << csvEncode(n.name)        << '|'
          << csvEncode(n.partyName)   << '|'
          << csvEncode(n.partySlogan) << '|'
          << csvEncode(n.symbol)      << '|'
          << n.voteCount              << '|'
          << (n.active ? "1" : "0")  << "\n";
    }
}
bool isResultDeclared() {
    ifstream f(RESULT_FILE);
    if (!f) return false;

    string status;
    getline(f, status);

    return status == "1";
}

void setResultDeclared(bool status) {
    ofstream f(RESULT_FILE);
    f << (status ? "1" : "0");
}

// Seed default nominees if file doesn't exist
void seedNominees() {
    ifstream f(NOMINEES_FILE);
    if (f.good()) return; // already exists
    f.close();
    vector<Nominee> defaults = {
        {"N001","Ahmed Khan",    "Pakistan Progress Party",  "Aage Barho, Pakistan Banao!",    "[PPP]", 0, true},
        {"N002","Fatima Malik",  "National Unity Movement",  "Ek Qaum, Ek Awaz, Ek Mustaqbil!","[NUM]", 0, true},
        {"N003","Bilal Chaudhry","Green Future League",      "Sabz Pakistan, Khushaal Pakistan!","[GFL]",0, true},
        {"N004","Sana Qureshi",  "Justice For All Party",    "Insaaf, Ittehad, Taraqqui!",     "[JFA]", 0, true},
    };
    saveNominees(defaults);
}

// ─────────────────────────────────────────────
//  LOOKUP HELPERS
// ─────────────────────────────────────────────
int findUser(const vector<User>& users, const string& username) {
    for (int i = 0; i < (int)users.size(); i++)
        if (toLower(users[i].username) == toLower(username)) return i;
    return -1;
}
int findUserByCNIC(const vector<User>& users, const string& cnic) {
    for (int i = 0; i < (int)users.size(); i++)
        if (users[i].cnic == cnic) return i;
    return -1;
}
int findNominee(const vector<Nominee>& n, const string& id) {
    for (int i = 0; i < (int)n.size(); i++)
        if (n[i].id == id) return i;
    return -1;
}
void registerUser() {
    printHeader("USER REGISTRATION");

    auto users = loadUsers();
    User u;

    cout << "  Fill in all fields to register as a voter.\n\n";
    cout << "  Full Name        : ";
    getline(cin, u.fullName);
    u.fullName = trim(u.fullName);
    if (u.fullName.empty()) { cout << "  [!] Name cannot be empty.\n"; pause(); return; }
    cout << "  Username         : ";
    getline(cin, u.username);
    u.username = trim(u.username);
    if (u.username.empty()) { cout << "  [!] Username cannot be empty.\n"; pause(); return; }
    if (findUser(users, u.username) != -1) {
        cout << "  [!] Username already taken. Choose another.\n"; pause(); return;
    }
    cout << "  CNIC (XXXXX-XXXXXXX-X) : ";
    getline(cin, u.cnic);
    u.cnic = trim(u.cnic);
    if (!isValidCNIC(u.cnic)) {
        cout << "  [!] Invalid CNIC format. Registration failed.\n"; pause(); return;
    }
    if (findUserByCNIC(users, u.cnic) != -1) {
        cout << "  [!] This CNIC is already registered.\n"; pause(); return;
    }
    cout << "  Date of Birth (DD-MM-YYYY) : ";
    getline(cin, u.dob);
    u.dob = trim(u.dob);
    int age = calculateAge(u.dob);
    if (age == -1) {
        cout << "  [!] Invalid date format. Use DD-MM-YYYY (e.g. 15-08-1995).\n";
        pause();
        return;
    }
    if (age < 18) {
        cout << "  [!] Age Restriction: You must be at least 18 years old to register.\n";
        cout << "      Your calculated age: " << age << " year(s).\n";
        cout << "      Registration is only open to citizens aged 18 and above.\n";
        pause();
        return;
    }
    cout << "  City             : ";
    getline(cin, u.city);
    u.city = trim(u.city);
    string pass1 = getPassword("  Password         : ");
    string pass2 = getPassword("  Confirm Password : ");
    if (pass1 != pass2) {
        cout << "  [!] Passwords do not match.\n"; pause(); return;
    }
    if (pass1.size() < 8) {
        cout << "  [!] Password must be at least 8 characters.\n"; pause(); return;
    }
    u.password = pass1;

    u.hasVoted     = false;
    u.votedFor     = "";
    u.registeredAt = currentTimestamp();  // Live system timestamp at moment of registration

    users.push_back(u);
    saveUsers(users);

    cout << "\n";
    printLine('-');
    cout << "  ✔  Registration successful! Welcome, " << u.fullName << "!\n";
    cout << "     Your username    : " << u.username << "\n";
    cout << "     Registered at   : " << u.registeredAt << "\n";
    printLine('-');
    pause();
}

void forgotPassword() {
    printHeader("FORGOT PASSWORD — RECOVERY");

    cout << "  Password recover karne ke liye apni identity verify karein.\n\n";

    // Step 1: Username
    cout << "  Username         : ";
    string uname; getline(cin, uname);
    uname = trim(uname);
    if (uname.empty()) { cout << "  [!] Username khali nahi ho sakta.\n"; pause(); return; }

    auto users = loadUsers();
    int idx = findUser(users, uname);
    if (idx == -1) {
        cout << "\n  [!] Ye username register nahi hai.\n";
        pause();
        return;
    }

    User& u = users[idx];

    // Step 2: Verify CNIC
    cout << "  CNIC (XXXXX-XXXXXXX-X) : ";
    string cnic; getline(cin, cnic);
    cnic = trim(cnic);
    if (cnic != u.cnic) {
        cout << "\n  [!] CNIC match nahi kiya. Recovery fail.\n";
        pause();
        return;
    }

    // Step 3: Verify Date of Birth
    cout << "  Date of Birth (DD-MM-YYYY) : ";
    string dob; getline(cin, dob);
    dob = trim(dob);
    if (dob != u.dob) {
        cout << "\n  [!] Date of birth match nahi kiya. Recovery fail.\n";
        pause();
        return;
    }

    // Step 4: Verify Full Name
    cout << "  Full Name        : ";
    string fname; getline(cin, fname);
    fname = trim(fname);
    if (toLower(fname) != toLower(u.fullName)) {
        cout << "\n  [!] Naam match nahi kiya. Recovery fail.\n";
        pause();
        return;
    }

    // All checks passed — allow new password
    cout << "\n";
    printLine('-');
    cout << "  ✔  Identity verified! Ab naya password set karein.\n";
    printLine('-');
    cout << "\n";

    string newPass1 = getPassword("  Naya Password        : ");
    if (newPass1.size() < 8) {
        cout << "  [!] Password kam az kam 8 characters ka hona chahiye.\n";
        pause();
        return;
    }
    string newPass2 = getPassword("  Password Confirm karein : ");
    if (newPass1 != newPass2) {
        cout << "  [!] Dono passwords match nahi kiye.\n";
        pause();
        return;
    }

    u.password = newPass1;
    saveUsers(users);

    cout << "\n";
    printLine('*');
    cout << "  ✔  Password successfully reset ho gaya!\n";
    cout << "     Ab naye password se login karein.\n";
    printLine('*');
    pause();
}

int loginUser(vector<User>& users) {
    printHeader("VOTER LOGIN");

    cout << "  Username : ";
    string uname;
    getline(cin, uname);
    uname = trim(uname);

    string pass = getPassword("  Password : ");

    int idx = findUser(users, uname);
    if (idx == -1 || users[idx].password != pass) {
        cout << "\n  [!] Invalid username or password.\n";
        cout << "  [?] Password bhool gaye? Main menu mein 'Forgot Password' option use karein.\n";
        pause();
        return -1;
    }
    cout << "\n  ✔  Login successful! Welcome, " << users[idx].fullName << ".\n";
    pause();
    return idx;
}

void displayNominees(const vector<Nominee>& nominees, bool showVotes = false) {
    printLine('-');
    cout << "  " << left
         << setw(6)  << "ID"
         << setw(22) << "Nominee Name"
         << setw(28) << "Party"
         << setw(8)  << "Symbol";
    if (showVotes) cout << setw(8) << "Votes";
    cout << "\n";
    printLine('-');
    for (auto& n : nominees) {
        if (!n.active) continue;
        cout << "  " << left
             << setw(6)  << n.id
             << setw(22) << n.name
             << setw(28) << n.partyName
             << setw(8)  << n.symbol;
        if (showVotes) cout << setw(8) << n.voteCount;
        cout << "\n";
        cout << "     Slogan: \"" << n.partySlogan << "\"\n";
        printLine(' ', 58);
    }
    printLine('-');
}
void castVote(User& user, vector<User>& allUsers) {
    printHeader("CAST YOUR VOTE");

    if (user.hasVoted) {
        cout << "  [!] You have already cast your vote.\n";
        cout << "      Each voter may vote only once.\n";
        pause();
        return;
    }

    auto nominees = loadNominees();
    bool anyActive = false;
    for (auto& n : nominees) if (n.active) { anyActive = true; break; }

    if (!anyActive) {
        cout << "  [!] No active nominees. Voting is not open yet.\n";
        pause();
        return;
    }

    cout << "  Dear " << user.fullName << ", please review the nominees:\n\n";
    displayNominees(nominees);

    cout << "\n  Enter the Nominee ID you wish to vote for: ";
    string choice;
    getline(cin, choice);
    choice = trim(choice);

    int nIdx = findNominee(nominees, choice);
    if (nIdx == -1 || !nominees[nIdx].active) {
        cout << "  [!] Invalid Nominee ID.\n";
        pause();
        return;
    }
    cout << "\n  You are voting for: " << nominees[nIdx].name
         << " (" << nominees[nIdx].partyName << ")\n";
    cout << "  Confirm? (yes/no): ";
    string conf;
    getline(cin, conf);
    if (toLower(trim(conf)) != "yes") {
        cout << "  Vote cancelled.\n";
        pause();
        return;
    }
    // Update nominee vote count
    nominees[nIdx].voteCount++;
    saveNominees(nominees);
    // Update user record
    user.hasVoted = true;
    user.votedFor = nominees[nIdx].id;

    int uIdx = findUser(allUsers, user.username);
    if (uIdx != -1) {
        allUsers[uIdx].hasVoted = true;
        allUsers[uIdx].votedFor = nominees[nIdx].id;
    }
    saveUsers(allUsers);

    cout << "\n";
    printLine('*');
    cout << "  ★  VOTE CAST SUCCESSFULLY!\n";
    cout << "     You voted for: " << nominees[nIdx].name << "\n";
    cout << "     Party        : " << nominees[nIdx].partyName << "\n";
    cout << "     Slogan       : \"" << nominees[nIdx].partySlogan << "\"\n";
    printLine('*');
    pause();
}
void viewResults() {
    printHeader("ELECTION RESULTS");

    if (!isResultDeclared()) {
        cout << "  ┌─────────────────────────────────────────────────┐\n";
        cout << "  │                                                 │\n";
        cout << "  │   Results have not been declared yet.           │\n";
        cout << "  │                                                 │\n";
        cout << "  │   Only the admin can officially declare         │\n";
        cout << "  │   the election results.                         │\n";
        cout << "  │                                                 │\n";
        cout << "  └─────────────────────────────────────────────────┘\n";

        pause();
        return;
    }

    auto nominees = loadNominees();

    int totalVotes = 0;
    for (auto& n : nominees)
        totalVotes += n.voteCount;

    sort(nominees.begin(), nominees.end(),
         [](const Nominee& a, const Nominee& b) {
             return a.voteCount > b.voteCount;
         });

    cout << "  " << left
         << setw(5)  << "Rank"
         << setw(22) << "Nominee"
         << setw(28) << "Party"
         << setw(8)  << "Votes"
         << "Share\n";

    printLine('=');

    for (int i = 0; i < (int)nominees.size(); i++) {
        double pct = totalVotes > 0
            ? (100.0 * nominees[i].voteCount / totalVotes)
            : 0;

        cout << "  " << left
             << setw(5)  << ("#" + to_string(i + 1))
             << setw(22) << nominees[i].name
             << setw(28) << nominees[i].partyName
             << setw(8)  << nominees[i].voteCount
             << fixed << setprecision(1) << pct << "%\n";
    }

    printLine('=');

    if (!nominees.empty()) {
        cout << "\n  WINNER: " << nominees[0].name
             << " (" << nominees[0].partyName << ")\n";
    }

    pause();
}
void userDashboard(User user, vector<User> users) {
    while (true) {
        users = loadUsers();
        int idx = findUser(users, user.username);
        if (idx != -1) user = users[idx];

        printHeader("VOTER DASHBOARD");
        cout << "  Name    : " << user.fullName << "\n";
        cout << "  CNIC    : " << user.cnic << "\n";
        cout << "  City    : " << user.city << "\n";
        cout << "  Status  : " << (user.hasVoted ? "✔ Voted" : "✗ Not Voted") << "\n";
        if (user.hasVoted) {
            auto nominees = loadNominees();
            int ni = findNominee(nominees, user.votedFor);
            if (ni != -1)
                cout << "  Voted For: " << nominees[ni].name << " (" << nominees[ni].partyName << ")\n";
        }
        cout << "\n";
        printLine('-');
        cout << "  [1] Cast Vote\n";
        cout << "  [2] Election Results (Sealed Until Declared)\n";
        cout << "  [3] View Nominees & Parties\n";
        cout << "  [4] My Profile\n";
        cout << "  [0] Logout\n";
        printLine('-');
        cout << "  Choice: ";
        string ch;
        getline(cin, ch);

        if      (ch == "1") castVote(user, users);
        else if (ch == "2") viewResults();   // shows sealed notice
        else if (ch == "3") {
            printHeader("NOMINEES & PARTIES");
            auto nominees = loadNominees();
            displayNominees(nominees);
            pause();
        }
        else if (ch == "4") {
            printHeader("MY PROFILE");
            cout << "  Full Name      : " << user.fullName << "\n";
            cout << "  Username       : " << user.username << "\n";
            cout << "  CNIC           : " << user.cnic     << "\n";
            cout << "  Date of Birth  : " << user.dob      << "\n";
            cout << "  City           : " << user.city     << "\n";
            cout << "  Registered At  : " << user.registeredAt << "\n";
            cout << "  Voting Status  : " << (user.hasVoted ? "Voted" : "Not Voted") << "\n";
            pause();
        }
        else if (ch == "0") break;
    }
}

void adminViewUsers() {
    printHeader("ADMIN — ALL REGISTERED VOTERS");
    auto users = loadUsers();
    if (users.empty()) { cout << "  No users registered yet.\n"; pause(); return; }

    cout << "  " << left
         << setw(16) << "Username"
         << setw(22) << "Full Name"
         << setw(16) << "CNIC"
         << setw(12) << "City"
         << setw(10) << "Password"
         << setw(10) << "Status"
         << setw(22) << "Registered At"
         << "Voted For\n";
    printLine('-', 70);

    auto nominees = loadNominees();
    for (auto& u : users) {
        string status   = u.hasVoted ? "Voted" : "Pending";
        string votedFor = "-";
        if (u.hasVoted) {
            int ni = findNominee(nominees, u.votedFor);
            votedFor = (ni != -1) ? nominees[ni].name : u.votedFor;
        }
        // Password hidden for admin — show masked version
        string maskedPass = string(min((int)u.password.size(), 8), '*');

        cout << "  " << left
             << setw(16) << u.username
             << setw(22) << u.fullName
             << setw(16) << u.cnic
             << setw(12) << u.city
             << setw(10) << maskedPass
             << setw(10) << status
             << setw(22) << u.registeredAt
             << votedFor << "\n";
    }
    printLine('-', 70);
    cout << "  Total Voters: " << users.size() << "\n";
    cout << "  Note: Passwords are hidden for security.\n";
    pause();
}
void adminManageNominees() {
    while (true) {
        printHeader("ADMIN — MANAGE NOMINEES");
        auto nominees = loadNominees();

        cout << "  " << left
             << setw(6)  << "ID"
             << setw(22) << "Nominee"
             << setw(28) << "Party"
             << setw(8)  << "Votes"
             << "Active\n";
        printLine('-');
        for (auto& n : nominees) {
            cout << "  " << left
                 << setw(6)  << n.id
                 << setw(22) << n.name
                 << setw(28) << n.partyName
                 << setw(8)  << n.voteCount
                 << (n.active ? "Yes" : "No") << "\n";
        }
        printLine('-');

        cout << "\n  [1] Add New Nominee\n";
        cout << "  [2] Toggle Active/Inactive\n";
        cout << "  [3] Delete Nominee\n";
        cout << "  [4] Edit Nominee\n";
        cout << "  [0] Back\n";
        cout << "  Choice: ";
        string ch; getline(cin, ch);

        if (ch == "0") break;

        else if (ch == "1") {
            printHeader("ADD NOMINEE");
            Nominee n;
            // Auto-generate ID
            int maxId = 0;
            for (auto& ex : nominees) {
                try { maxId = max(maxId, stoi(ex.id.substr(1))); } catch (...) {}
            }
            stringstream ss;
            ss << "N" << setfill('0') << setw(3) << (maxId + 1);
            n.id = ss.str();

            cout << "  Nominee Name   : "; getline(cin, n.name); n.name = trim(n.name);
            cout << "  Party Name     : "; getline(cin, n.partyName); n.partyName = trim(n.partyName);
            cout << "  Party Slogan   : "; getline(cin, n.partySlogan); n.partySlogan = trim(n.partySlogan);
            cout << "  Party Symbol   : "; getline(cin, n.symbol); n.symbol = trim(n.symbol);
            n.voteCount = 0;
            n.active    = true;

            if (n.name.empty() || n.partyName.empty()) {
                cout << "  [!] Name and Party are required.\n";
            } else {
                nominees.push_back(n);
                saveNominees(nominees);
                cout << "  ✔ Nominee added with ID: " << n.id << "\n";
            }
            pause();
        }

        else if (ch == "2") {
            cout << "  Enter Nominee ID to toggle: ";
            string id; getline(cin, id);
            int ni = findNominee(nominees, trim(id));
            if (ni == -1) { cout << "  [!] Nominee not found.\n"; }
            else {
                nominees[ni].active = !nominees[ni].active;
                saveNominees(nominees);
                cout << "  ✔ Nominee " << nominees[ni].name << " is now "
                     << (nominees[ni].active ? "Active" : "Inactive") << ".\n";
            }
            pause();
        }

        else if (ch == "3") {
            cout << "  Enter Nominee ID to delete: ";
            string id; getline(cin, id);
            int ni = findNominee(nominees, trim(id));
            if (ni == -1) { cout << "  [!] Nominee not found.\n"; }
            else {
                cout << "  Delete " << nominees[ni].name << "? (yes/no): ";
                string conf; getline(cin, conf);
                if (toLower(trim(conf)) == "yes") {
                    nominees.erase(nominees.begin() + ni);
                    saveNominees(nominees);
                    cout << "  ✔ Nominee deleted.\n";
                } else { cout << "  Cancelled.\n"; }
            }
            pause();
        }

        else if (ch == "4") {
            cout << "  Enter Nominee ID to edit: ";
            string id; getline(cin, id);
            int ni = findNominee(nominees, trim(id));
            if (ni == -1) { cout << "  [!] Nominee not found.\n"; }
            else {
                Nominee& n = nominees[ni];
                cout << "  Name [" << n.name << "]: ";
                string tmp; getline(cin, tmp); if (!trim(tmp).empty()) n.name = trim(tmp);
                cout << "  Party [" << n.partyName << "]: ";
                getline(cin, tmp); if (!trim(tmp).empty()) n.partyName = trim(tmp);
                cout << "  Slogan [" << n.partySlogan << "]: ";
                getline(cin, tmp); if (!trim(tmp).empty()) n.partySlogan = trim(tmp);
                cout << "  Symbol [" << n.symbol << "]: ";
                getline(cin, tmp); if (!trim(tmp).empty()) n.symbol = trim(tmp);
                saveNominees(nominees);
                cout << "  ✔ Nominee updated.\n";
            }
            pause();
        }
    }
}
void adminDeclareResults() {
	setResultDeclared(true);
    printHeader("ADMIN — DECLARE ELECTION RESULTS");
    auto nominees = loadNominees();
    auto users    = loadUsers();

    int totalVotes = 0;
    for (auto& n : nominees) totalVotes += n.voteCount;
    int totalVoters  = (int)users.size();
    int votedCount   = 0;
    for (auto& u : users) if (u.hasVoted) votedCount++;

    cout << "  ┌─ ELECTION STATISTICS ───────────────────────────┐\n";
    cout << "  │  Total Registered Voters : " << setw(5) << totalVoters   << "                    │\n";
    cout << "  │  Votes Cast              : " << setw(5) << votedCount    << "                    │\n";
    cout << "  │  Abstained               : " << setw(5) << (totalVoters - votedCount) << "                    │\n";
    cout << "  │  Voter Turnout           : ";
    if (totalVoters > 0)
        cout << fixed << setprecision(1) << (100.0 * votedCount / totalVoters) << "%";
    else cout << "N/A  ";
    cout << "                  │\n";
    cout << "  └─────────────────────────────────────────────────┘\n\n";
    sort(nominees.begin(), nominees.end(),
         [](const Nominee& a, const Nominee& b){ return a.voteCount > b.voteCount; });

    cout << "  " << left
         << setw(5)  << "Rank"
         << setw(22) << "Nominee"
         << setw(28) << "Party"
         << setw(8)  << "Votes"
         << "Share\n";
    printLine('=');

    for (int i = 0; i < (int)nominees.size(); i++) {
        auto& n = nominees[i];
        double pct = totalVotes > 0 ? 100.0 * n.voteCount / totalVotes : 0.0;
        string bar(static_cast<int>(pct / 5), '#');
        cout << "  " << left
             << setw(5)  << ("#" + to_string(i+1))
             << setw(22) << n.name
             << setw(28) << n.partyName
             << setw(8)  << n.voteCount;
        cout << fixed << setprecision(1) << pct << "% " << bar << "\n";
    }
    printLine('=');

    if (!nominees.empty() && totalVotes > 0) {
        auto& w = nominees[0];
        double winPct = 100.0 * w.voteCount / totalVotes;
        cout << "\n";
        printLine('*');
        cout << "  ★★★  WINNER DECLARED  ★★★\n\n";
        cout << "  Nominee : " << w.name << "\n";
        cout << "  Party   : " << w.partyName << "\n";
        cout << "  Slogan  : \"" << w.partySlogan << "\"\n";
        cout << "  Votes   : " << w.voteCount << " (" << fixed << setprecision(1) << winPct << "%)\n";
        printLine('*');
    }
    pause();
}
void adminResetVote() {
    printHeader("ADMIN — RESET VOTER RECORD");
    cout << "  Enter username to reset: ";
    string uname; getline(cin, uname);

    auto users = loadUsers();
    int idx = findUser(users, trim(uname));
    if (idx == -1) { cout << "  [!] User not found.\n"; pause(); return; }

    if (!users[idx].hasVoted) {
        cout << "  [!] This user has not voted yet.\n"; pause(); return;
    }

    // Revert nominee vote count
    auto nominees = loadNominees();
    int ni = findNominee(nominees, users[idx].votedFor);
    if (ni != -1 && nominees[ni].voteCount > 0) {
        nominees[ni].voteCount--;
        saveNominees(nominees);
    }

    users[idx].hasVoted = false;
    users[idx].votedFor = "";
    saveUsers(users);

    cout << "  ✔ Vote for " << users[idx].fullName << " has been reset.\n";
    pause();
}

void adminDeleteUser() {
    printHeader("ADMIN — DELETE USER");
    cout << "  Enter username to delete: ";
    string uname; getline(cin, uname);

    auto users = loadUsers();
    int idx = findUser(users, trim(uname));
    if (idx == -1) { cout << "  [!] User not found.\n"; pause(); return; }

    cout << "  Delete user \"" << users[idx].fullName << "\"? (yes/no): ";
    string conf; getline(cin, conf);
    if (toLower(trim(conf)) != "yes") { cout << "  Cancelled.\n"; pause(); return; }

    if (users[idx].hasVoted) {
        auto nominees = loadNominees();
        int ni = findNominee(nominees, users[idx].votedFor);
        if (ni != -1 && nominees[ni].voteCount > 0) {
            nominees[ni].voteCount--;
            saveNominees(nominees);
        }
    }

    users.erase(users.begin() + idx);
    saveUsers(users);
    cout << "  ✔ User deleted.\n";
    pause();
}

void adminNewElection() {
    printHeader("ADMIN — START NEW ELECTION");

    cout << "  ┌─────────────────────────────────────────────────────────┐\n";
    cout << "  │  WARNING: This will reset ALL votes and election data!  │\n";
    cout << "  │                                                         │\n";
    cout << "  │  The following will be cleared:                         │\n";
    cout << "  │    • All voter voting records (hasVoted = false)        │\n";
    cout << "  │    • All nominee vote counts (reset to 0)               │\n";
    cout << "  │    • Election result declaration status                 │\n";
    cout << "  │                                                         │\n";
    cout << "  │  Registered voters and nominees will be KEPT.           │\n";
    cout << "  └─────────────────────────────────────────────────────────┘\n\n";

    cout << "  Type 'NEW ELECTION' to confirm (case sensitive): ";
    string conf; getline(cin, conf);

    if (conf != "NEW ELECTION") {
        cout << "\n  [!] Confirmation failed. No changes made.\n";
        pause();
        return;
    }

    // Reset all users' voting status
    auto users = loadUsers();
    int resetCount = 0;
    for (auto& u : users) {
        if (u.hasVoted) {
            u.hasVoted = false;
            u.votedFor = "";
            resetCount++;
        }
    }
    saveUsers(users);

    // Reset all nominees' vote counts
    auto nominees = loadNominees();
    for (auto& n : nominees) {
        n.voteCount = 0;
    }
    saveNominees(nominees);

    // Reset result declared status
    setResultDeclared(false);

    string startTime = currentTimestamp();
    cout << "\n";
    printLine('*');
    cout << "  ✔  NEW ELECTION STARTED SUCCESSFULLY!\n\n";
    cout << "  Election Start Time : " << startTime << "\n";
    cout << "  Voters Reset        : " << resetCount << "\n";
    cout << "  Nominees Active     : " << nominees.size() << "\n";
    printLine('*');
    pause();
}

// ─────────────────────────────────────────────
//  ADMIN DASHBOARD
// ─────────────────────────────────────────────
void adminLogin() {
    printHeader("ADMIN LOGIN");
    cout << "  Admin Username : ";
    string uname; getline(cin, uname);
    string pass = getPassword("  Admin Password : ");

    if (trim(uname) != ADMIN_USERNAME || pass != ADMIN_PASSWORD) {
        cout << "\n  [!] Invalid admin credentials.\n";
        pause();
        return;
    }

    while (true) {
        printHeader("ADMIN PANEL");
        cout << "  Logged in as: Administrator\n\n";
        printLine('-');
        cout << "  [1] View All Registered Voters\n";
        cout << "  [2] Manage Nominees / Parties\n";
        cout << "  [3] Declare & View Election Results\n";
        cout << "  [4] Reset a Voter's Vote\n";
        cout << "  [5] Delete a Voter Account\n";
        cout << "  [6] Start New Election (Reset All Votes)\n";
        cout << "  [0] Logout\n";
        printLine('-');
        cout << "  Choice: ";
        string ch; getline(cin, ch);

        if      (ch == "1") adminViewUsers();
        else if (ch == "2") adminManageNominees();
        else if (ch == "3") adminDeclareResults();
        else if (ch == "4") adminResetVote();
        else if (ch == "5") adminDeleteUser();
        else if (ch == "6") adminNewElection();
        else if (ch == "0") break;
    }
}
int main() {
    seedNominees();  // Ensure nominees exist

    while (true) {
        printHeader("DIGITAL VOTING SYSTEM");
        cout << "  \"Your Vote, Your Voice, Your Future\"\n\n";
        printLine('-');
        cout << "  [1] Register as Voter\n";
        cout << "  [2] Login & Vote\n";
        cout << "  [3] Election Results (Declared by Admin Only)\n";
        cout << "  [4] View Nominees & Parties\n";
        cout << "  [5] Forgot Password\n";
        cout << "  [6] Admin Panel\n";
        cout << "  [0] Exit\n";
        printLine('-');
        cout << "  Choice: ";
        string ch; getline(cin, ch);

        if (ch == "1") {
            registerUser();
        }
        else if (ch == "2") {
            auto users = loadUsers();
            int idx = loginUser(users);
            if (idx != -1) {
                userDashboard(users[idx], users);
            }
        }
        else if (ch == "3") {
            viewResults();
        }
        else if (ch == "4") {
            printHeader("NOMINEES & PARTIES");
            auto nominees = loadNominees();
            cout << "  Below are all nominated candidates for the election:\n\n";
            for (auto& n : nominees) {
                if (!n.active) continue;
                printLine('-');
                cout << "  ID          : " << n.id         << "\n";
                cout << "  Nominee     : " << n.name       << "\n";
                cout << "  Party       : " << n.partyName  << "\n";
                cout << "  Slogan      : \"" << n.partySlogan << "\"\n";
                cout << "  Symbol      : " << n.symbol      << "\n";
            }
            printLine('-');
            pause();
        }
        else if (ch == "5") {
            forgotPassword();
        }
        else if (ch == "6") {
            adminLogin();
        }
        else if (ch == "0") {
            printHeader("GOODBYE");
            cout << "  Thank you for using Digital Voting System.\n";
            cout << "  Your vote matters!\n\n";
            break;
        }
    }
    return 0;
}