#include <iostream>
#include <string>
#include <mutex>
#include <fstream>
#include <vector>
#include <random>
#include <chrono>
#include <thread>
#include <sstream>

using namespace std;

class FieldsInt
{
private:
    int fld0;
    int fld1;
    mutable mutex mx;

    mutable string cachedTxt;
    mutable bool isDirty;

    void updateCached() const
    {
        cachedTxt = string("FieldsInt(") + to_string(fld0) + ", " + to_string(fld1) + ")";
        isDirty = false;
    }

public:
    FieldsInt(int a = 0, int b = 0)
        : fld0(a), fld1(b), cachedTxt(""), isDirty(true)
    {
    }

    int getFld0() const
    {
        lock_guard<mutex> lock(mx);
        return fld0;
    }

    void setFld0(int v)
    {
        lock_guard<mutex> lock(mx);
        fld0 = v;
        isDirty = true;
    }

    int getFld1() const
    {
        lock_guard<mutex> lock(mx);
        return fld1;
    }

    void setFld1(int v)
    {
        lock_guard<mutex> lock(mx);
        fld1 = v;
        isDirty = true;
    }

    operator string() const
    {
        lock_guard<mutex> lock(mx);

        if (isDirty)
        {
            updateCached();
        }
        return cachedTxt;
    }
};

enum class ActionType { W0, R0, W1, R1, STR };

ActionType chooseActionPercent(int r, int pW0, int pR0, int pW1, int pR1, int pStr)
{
    int borderW0 = pW0;
    int borderR0 = borderW0 + pR0;
    int borderW1 = borderR0 + pW1;
    int borderR1 = borderW1 + pR1;

    if (r < borderW0) return ActionType::W0;
    if (r < borderR0) return ActionType::R0;
    if (r < borderW1) return ActionType::W1;
    if (r < borderR1) return ActionType::R1;
    return ActionType::STR;
}

void createDemoFile(const string& fname,
    int opsCount,
    int pW0, int pR0,
    int pW1, int pR1,
    int pStr)
{
    ofstream fout(fname);
    if (!fout.is_open())
    {
        cerr << "Could not open file for writing: " << fname << endl;
        return;
    }

    random_device rd;
    mt19937 gen(rd());
    uniform_int_distribution<int> rnd100(0, 99);
    uniform_int_distribution<int> rndVal(1, 1000);

    for (int i = 0; i < opsCount; ++i)
    {
        int r = rnd100(gen);
        ActionType act = chooseActionPercent(r, pW0, pR0, pW1, pR1, pStr);

        switch (act)
        {
        case ActionType::W0:
            fout << "write 0 " << rndVal(gen) << "\n";
            break;
        case ActionType::R0:
            fout << "read 0\n";
            break;
        case ActionType::W1:
            fout << "write 1 " << rndVal(gen) << "\n";
            break;
        case ActionType::R1:
            fout << "read 1\n";
            break;
        case ActionType::STR:
            fout << "string\n";
            break;
        }
    }
}

vector<string> readFileWithAction(const string& fname)
{
    vector<string> lines;
    ifstream fin(fname);
    if (!fin.is_open())
    {
        cerr << "Could not open file for reading: " << fname << endl;
        return lines;
    }
    string line;
    while (std::getline(fin, line))
    {
        if (!line.empty())
            lines.push_back(line);
    }
    return lines;
}

void runOperationsOnStruct(const vector<string>& ops, FieldsInt& obj)
{
    for (const string& line : ops)
    {
        if (line.empty()) continue;

        string cmd;
        int fieldId = 0;
        int value = 0;
        stringstream ss(line);
        ss >> cmd;

        if (cmd == "write")
        {
            ss >> fieldId >> value;
            if (fieldId == 0)
                obj.setFld0(value);
            else
                obj.setFld1(value);
        }
        else if (cmd == "read")
        {
            ss >> fieldId;
            if (fieldId == 0)
                obj.getFld0();
            else
                obj.getFld1();
        }
        else if (cmd == "string")
        {
            string(obj);
        }
    }
}

long long measureTime(const vector<vector<string>>& allOps,
    int threadsCount,
    const string& label)
{
    FieldsInt sharedObj;

    auto tBegin = chrono::high_resolution_clock::now();

    vector<thread> thr;
    thr.reserve(threadsCount);

    for (int i = 0; i < threadsCount; ++i)
    {
        thr.emplace_back([&sharedObj, &allOps, i]()
            {
                runOperationsOnStruct(allOps[i], sharedObj);
            });
    }

    for (auto& t : thr)
        t.join();

    auto tEnd = chrono::high_resolution_clock::now();
    long long ms =
        chrono::duration_cast<chrono::milliseconds>(tEnd - tBegin).count();

    cout << label << " (" << threadsCount
        << " flow) : " << ms << " ms" << endl;

    return ms;
}

int main()
{
    const int OPS_PER_FILE = 100000;

    for (int t = 1; t <= 3; ++t)
    {
        string name = "opsA_t" + to_string(t) + ".txt";
        createDemoFile(name, OPS_PER_FILE,
            5, 20, 5, 20, 50);
    }

    for (int t = 1; t <= 3; ++t)
    {
        string name = "opsB_t" + to_string(t) + ".txt";
        createDemoFile(name, OPS_PER_FILE,
            20, 20, 20, 20, 20);
    }

    for (int t = 1; t <= 3; ++t)
    {
        string name = "opsC_t" + to_string(t) + ".txt";
        createDemoFile(name, OPS_PER_FILE,
            5, 5, 5, 5, 80);
    }

    for (int thrCount = 1; thrCount <= 3; ++thrCount)
    {
        vector<vector<string>> allOps(thrCount);

        for (int i = 0; i < thrCount; ++i)
        {
            string name = "opsA_t" + to_string(i + 1) + ".txt";
            allOps[i] = readFileWithAction(name);
        }

        measureTime(allOps, thrCount,
            "frequencies from the variant");
    }

    for (int thrCount = 1; thrCount <= 3; ++thrCount)
    {
        vector<vector<string>> allOps(thrCount);
        for (int i = 0; i < thrCount; ++i)
        {
            string name = "opsB_t" + to_string(i + 1) + ".txt";
            allOps[i] = readFileWithAction(name);
        }

        measureTime(allOps, thrCount,
            "all frequencies are equal");
    }

    for (int thrCount = 1; thrCount <= 3; ++thrCount)
    {
        vector<vector<string>> allOps(thrCount);
        for (int i = 0; i < thrCount; ++i)
        {
            string name = "opsC_t" + to_string(i + 1) + ".txt";
            allOps[i] = readFileWithAction(name);
        }

        measureTime(allOps, thrCount,
            "frequencies of variant (r5, w5, r5, w5, s80)");
    }

    return 0;
}
