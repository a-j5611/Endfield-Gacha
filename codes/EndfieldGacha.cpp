/*
终末地抽卡模拟器
制作者：爱写作业的好汉（https://space.bilibili.com/3546375050496178）
制作时间：2026.7.12：完成+加入1.0~1.4卡池
    2026.7.15：添加计算出率（分星级、角色）
    2026.7.16：完善1.4卡池信息 添加UTF-8编码运行 添加计算嵌晶玉和衍质源石数量
    2026.7.18：添加1.0~1.2可歪限定 补充声明 修改计算衍质源石向上取整 添加计算武库配额及申领次数
    2026.8.9：完善1.0卡池逻辑（三卡池可歪限定互通） 修改信物抽取逻辑（非保底，为附加奖励）
    2026.10.2：按游戏实际机制重写保底逻辑（软保底第66抽起每抽+5%） 修正辉光庆典特殊寻访与重构寻访 修正1.4/1.5卡池信息 修正货币换算与武库配额数值
    2026.10.9：修复了1.5下半伊冯卡池的结束时间错误（2026.10.14=>2026.10.15）（release将于终末地1.6更新后上传）
    2026.10.17：添加了1.6版本卡池
    2026.11.28~2026.11.29、2026.12.5~2026.12.6：重写源代码，添加历史记录保存，优化更新方式，添加1.7版本卡池
    2026.12.17：修复了不可抽取干员的bug，添加1.7干员 米米诺
*/

// ======导入头文件 开始======

#include<iostream>
#include<fstream>
#include<sstream>
#include<queue>
#include<iterator>
#include<vector>
#include<string>
#include<ctime>
#include<map>
#include<windows.h>
#include<cstdlib>
#include<cstring>
#include<iomanip>
#include<algorithm>
#include<shellapi.h>

using namespace std;

// ======导入头文件 结束======

// ======结构体定义 开始======

// 比较两个版本号（数值比较，"1.2" < "1.10"；"0" 也能正确处理）
bool VersionLess(const string& a, const string& b)
{
    int a1 = 0, a2 = 0, b1 = 0, b2 = 0;
    char dot = 0;
    istringstream sa(a), sb(b);
    sa >> a1; if(sa >> dot) sa >> a2;
    sb >> b1; if(sb >> dot) sb >> b2;
    if(a1 != b1) return a1 < b1;
    return a2 < b2;
}

struct CHARACTER                     // 角色信息结构体
{
    string Chinese;                  // 中文名
    string English;                  // 英文名
    string WebSite;                  // 介绍网站
    string FirstAppearVersion;       // 第一次出现的版本
    int FirstAppearPool;             // 第一次出现的卡池编号（-1=常驻池，-2=不属于任何卡池，其余为 1~卡池总数）
    short star;                      // 星级    
    // 排序：星级从高到低 → 首次出现版本从早到晚（优先按版本）→ 同版本内按卡池先后
    bool operator<(const CHARACTER& c) const
    {
        if(star != c.star) return star > c.star;
        if(FirstAppearVersion != c.FirstAppearVersion)
            return VersionLess(FirstAppearVersion, c.FirstAppearVersion);
        if(FirstAppearPool != c.FirstAppearPool)
            return FirstAppearPool < c.FirstAppearPool;
        return Chinese < c.Chinese;      // 仍相同则按中文名，保证顺序稳定
    }
};

struct VERSION                       // 版本信息结构体
{
    struct POOL                      // 卡池信息结构体
    {
        struct SPECIALTHING          // 集中复刻特殊调用凭证（仅限PoolType==3）
        {
            string name;             // 名
            int Cnt = 0;             // 数量
        };
        string VersionId;            // 所属版本号
        string Name;                 // 卡池名
        string Time;                 // 时间（日期）
        short PoolType;              // 卡池类型（
        short CharacterCnt[8];       // 不同星级的角色数量（以下标作为星级，7星为6星UP，其他星级对应）
        bool FreeGacha = false;      // 本次进入程序是否已用免费十连
        bool HeadHuntingDossier = false;// 本次进入程序是否已用寻访情报书
        bool FirstUp = true;         // 本次进入程序是否为第一次抽取
        int PullCount = 0;           // 本池累计寻访次数（免费十连不计入）
        SPECIALTHING SpecialThing;   // 特殊调用凭证
        vector<string>Character[8];  // 角色列表，下边与上同理
    };
    string Name;                     // 版本名
    string Id;                       // 版本号
    string Time;                     // 时间（日期）
    vector<POOL>Pool;                // 卡池列表
    map<string,int>PoolId;           // 卡池在 Pool 中的下标，已卡池名作键
};

struct HISTORY                       // 历史记录结构体
{
    string Version;                  // 所属版本号
    string Pool;                     // 卡池名
    string CharacterName;            // 角色名
    short star;                      // 角色星级
};

// ======结构体定义 结束======

// ======全局变量定义 开始======

vector<CHARACTER>AllCharacterList;   // 全部角色信息
map<string,int>CharacterId;          // 角色在 AllCharacterList 中的下标，用中文名作键
map<string,long long>CharacterCnt;   // 已有角色数量，用中文名作键
vector<VERSION>Version;              // 版本列表
map<string,int>VersionId;            // 版本在 Version 中的下标，用版本号作键
queue<HISTORY>GachaHistory;          // 抽卡历史缓存
long long ArsenalTicket;             // 武库配额数量统计
long long Oroberyl;                  // 嵌晶玉数量统计
long long HeadHuntingDossier;        // 寻访情报书数量统计 

// ======全局变量定义 结束======

// ======信息读入与保存 开始======
string GetDataPath(const string& file);   // 以 exe 目录为基准拼数据文件路径（定义见下方工具函数）
int DisplayWidth(const string& s);        // 字符串显示宽度（中文占2列）
string PadToWidth(const string& s, int width);  // 右侧补空格到指定显示宽度

// 有报错（如文件缺失/格式错误）一律返回 false；否则返回 true

bool ReadCharacterList()             // 读取角色列表 
{
    AllCharacterList.clear();        // 防止多次读取导致重复
    ifstream INPUT(GetDataPath("files\\Character.txt"));// 读取 Character.txt
    if(!INPUT.is_open())             // 保证文件存在并顺利打开 
    {
        system("cls");
        cout << "请检查/files/Character.txt是否存在！\n";
        return false;
    }
    int n = 0;
    if(!(INPUT >> n) || n <= 0 || n > 100000)// 首行必须是合理的角色数量
    {
        system("cls");
        cout << "请检查 files/Character.txt 首行是否为角色数量！\n";
        return false;
    }

    for(int idx = 0; idx < n; idx++)
    {
        string s1, s2, s3, s4;
        short i1 = 0,i2 = 0;
        if(!(INPUT >> s1) || !(INPUT >> s2) || !(INPUT >> s3) || !(INPUT >> s4) || !(INPUT >> i1) || !(INPUT >> i2))
        {
            system("cls");
            cout << "请检查 files/Character.txt 第 " << idx + 1 << " 条记录（字段不足或类型不符）！\n";
            AllCharacterList.clear();
            CharacterId.clear();
            return false;
        }
        if(i2 < 4 || i2 > 6)                       // 星级只能是 4/5/6
        {
            system("cls");
            cout << "请检查 files/Character.txt 第 " << idx + 1 << " 条记录的星级：" << i2 << " 不合法！\n";
            AllCharacterList.clear();
            CharacterId.clear();
            return false;
        }
        if(i1 == 0 || i1 < -2)                     // 卡池编号：-1=常驻池、-2=不属于任何卡池，或 ≥1
        {
            system("cls");
            cout << "请检查 files/Character.txt 第 " << idx + 1 << " 条记录的首次出现卡池编号：" << i1
                 << " 不合法（-1=常驻池，-2=不属于任何卡池，或 ≥1）！\n";
            AllCharacterList.clear();
            CharacterId.clear();
            return false;
        }
        if(CharacterId.count(s1))                  // 中文名重复
        {
            system("cls");
            cout << "请检查 files/Character.txt 第 " << idx + 1 << " 条记录的角色 \"" << s1 << "\" 重复！\n";
            AllCharacterList.clear();
            CharacterId.clear();
            return false;
        }
        CHARACTER c;
        c.Chinese = s1;
        c.English = s2;
        c.WebSite = s3;
        c.FirstAppearVersion = s4;
        c.FirstAppearPool = i1;
        c.star = i2;
        AllCharacterList.push_back(c);
        CharacterId[s1] = (int)AllCharacterList.size()-1;
    }

    string extra;
    if(INPUT >> extra)                             // 首行数量小于实际行数
    {
        system("cls");
        cout << "请检查 files/Character.txt 首行数量(" << n << ")与实际行数不符！\n";
        AllCharacterList.clear();
        CharacterId.clear();
        return false;
    }
    sort(AllCharacterList.begin(),AllCharacterList.end());
    for(size_t i = 0;i < AllCharacterList.size();i++) // 建立下标表
    {
        CharacterId[AllCharacterList[i].Chinese] = (int)i;
    }
    
    /*
    for(CHARACTER i : AllCharacterList) // 测试 ： 检验数据是否已经读入
    {
        cout << i.Chinese <<' '<< i.English <<' '<< i.WebSite <<' '<< i.FirstAppearVersion <<' '<< i.star <<'\n';
    }
    */
    return true;
}

// 版本号形如 1.0 / 1.6；常驻池用 0
bool IsVersionId(const string& s)
{
    if(s.empty()) return false;
    int dots = 0;
    for(size_t i = 0; i < s.size(); i++)
    {
        if(s[i] == '.')
        {
            if(++dots > 1) return false;
        }
        else if(s[i] < '0' || s[i] > '9') return false;
    }
    return s.front() != '.' && s.back() != '.';
}

bool ReadVersionsAndPools()          // 读取版本、卡池
{
    Version.clear();
    VersionId.clear();
    if(CharacterId.empty())          // 后面的交叉校验需要角色表
    {
        system("cls");
        cout << "请先读取角色列表（ReadCharacterList）再读取版本与卡池！\n";
        return false;
    }
    ifstream INPUT(GetDataPath("files\\VersionsAndPools.txt"));
    if(!INPUT.is_open())             // 保证文件存在并顺利打开
    {
        system("cls");
        cout << "请检查 files/VersionsAndPools.txt 是否存在！\n";
        return false;
    }
    int n = 0;
    if(!(INPUT >> n) || n <= 0 || n > 1000)      // 首行：版本数量
    {
        system("cls");
        cout << "请检查 files/VersionsAndPools.txt 首行是否为版本数量！\n";
        return false;
    }

    int poolNo = 0;                              // 全局卡池编号（按读取顺序从 1 开始）
    int standardPoolNo = 0;                      // 常驻池的编号（0 表示还没读到）
    map<string,vector<int> > AppearedPools;      // 角色 -> 出现过的卡池编号（用于交叉校验）

    
    for(int idx = 0; idx < n; idx++)
    {
        VERSION v;
        string s1, s2, s3;
        short i1 = 0;
        if(!(INPUT >> s1) || !(INPUT >> s2) || !(INPUT >> s3) || !(INPUT >> i1))
        {
            system("cls");
            cout << "请检查 files/VersionsAndPools.txt 第 " << idx + 1 << " 条版本记录（字段不足或类型不符）！\n";
            Version.clear(); VersionId.clear();
            return false;
        }
        if(!IsVersionId(s1))                     // 版本号格式
        {
            system("cls");
            cout << "请检查 files/VersionsAndPools.txt 第 " << idx + 1 << " 条版本记录的版本号 \"" << s1 << "\" 格式不正确！\n";
            Version.clear(); VersionId.clear();
            return false;
        }
        if(i1 <= 0 || i1 > 100)                  // 卡池数量
        {
            system("cls");
            cout << "请检查 files/VersionsAndPools.txt 第 " << idx + 1 << " 条版本记录的卡池数量 " << i1 << " 不合法！\n";
            Version.clear(); VersionId.clear();
            return false;
        }
        if(VersionId.count(s1))                  // 版本号重复
        {
            system("cls");
            cout << "请检查 files/VersionsAndPools.txt 第 " << idx + 1 << " 条版本记录的版本号 \"" << s1 << "\" 重复！\n";
            Version.clear(); VersionId.clear();
            return false;
        }
        v.Id = s1;
        v.Time = s2;
        v.Name = s3;
        v.Pool.resize(i1);                       // 必须先扩容，否则 v.Pool[idx2] 越界

        for(short idx2 = 0; idx2 < i1; idx2++)
        {
            string s4, s5;
            int total = 0, cnt7 = 0, cnt6 = 0, cnt5 = 0, cnt4 = 0;
            short type = 0;
            if(!(INPUT >> s4) || !(INPUT >> s5) || !(INPUT >> total) ||
               !(INPUT >> cnt7) || !(INPUT >> cnt6) || !(INPUT >> cnt5) ||
               !(INPUT >> cnt4) || !(INPUT >> type))
            {
                system("cls");
                cout << "请检查 files/VersionsAndPools.txt 第 " << idx + 1 << " 条版本记录的第 " << idx2 + 1
                     << " 条卡池记录（字段不足或类型不符）！\n";
                Version.clear(); VersionId.clear();
                return false;
            }
            if(cnt7 < 0 || cnt6 < 0 || cnt5 < 0 || cnt4 < 0)
            {
                system("cls");
                cout << "请检查 files/VersionsAndPools.txt 第 " << idx + 1 << " 条版本记录的第 " << idx2 + 1
                     << " 条卡池记录（角色数量不能为负）！\n";
                Version.clear(); VersionId.clear();
                return false;
            }
            if(total != cnt7 + cnt6 + cnt5 + cnt4)          // 总数 = 各星级之和
            {
                system("cls");
                cout << "请检查 files/VersionsAndPools.txt 第 " << idx + 1 << " 条版本记录的第 " << idx2 + 1
                     << " 条卡池记录（总数 " << total << " 与各星级之和 " << (cnt7 + cnt6 + cnt5 + cnt4) << " 不符）！\n";
                Version.clear(); VersionId.clear();
                return false;
            }
            if(type < 1 || type > 3)                        // 卡池类型 1/2/3
            {
                system("cls");
                cout << "请检查 files/VersionsAndPools.txt 第 " << idx + 1 << " 条版本记录的第 " << idx2 + 1
                     << " 条卡池记录（卡池类型 " << type << " 不合法，应为 1/2/3）！\n";
                Version.clear(); VersionId.clear();
                return false;
            }
            if(type == 2 && cnt7 != 0)                      // 常驻池不应有 UP
            {
                system("cls");
                cout << "请检查 files/VersionsAndPools.txt 第 " << idx + 1 << " 条版本记录的第 " << idx2 + 1
                     << " 条卡池记录（常驻池不应包含UP角色）！\n";
                Version.clear(); VersionId.clear();
                return false;
            }
            if(type == 2 && standardPoolNo != 0)            // 常驻池只能有一个
            {
                system("cls");
                cout << "请检查 files/VersionsAndPools.txt 第 " << idx + 1 << " 条版本记录的第 " << idx2 + 1
                     << " 条卡池记录（已经存在常驻池，编号 " << standardPoolNo << "，常驻池只能有一个）！\n";
                Version.clear(); VersionId.clear();
                return false;
            }
            if(type != 2 && cnt7 <= 0)                      // UP 卡池至少 1 个 UP
            {
                system("cls");
                cout << "请检查 files/VersionsAndPools.txt 第 " << idx + 1 << " 条版本记录的第 " << idx2 + 1
                     << " 条卡池记录（UP卡池至少需要 1 个UP角色）！\n";
                Version.clear(); VersionId.clear();
                return false;
            }

            v.Pool[idx2].VersionId = v.Id;
            v.Pool[idx2].Name = s4;
            v.Pool[idx2].Time = s5;
            v.Pool[idx2].PoolType = type;
            v.Pool[idx2].CharacterCnt[7] = (short)cnt7;
            v.Pool[idx2].CharacterCnt[6] = (short)cnt6;
            v.Pool[idx2].CharacterCnt[5] = (short)cnt5;
            v.Pool[idx2].CharacterCnt[4] = (short)cnt4;
            v.PoolId[s4] = idx2;
            // 集中复刻（类型3）默认凭证名，可由 Source.txt 中的记录覆盖
            if(type == 3 && v.Pool[idx2].SpecialThing.name.empty())
                v.Pool[idx2].SpecialThing.name = "流光庆时调用凭证";
            ++poolNo;
            if(type == 2) standardPoolNo = poolNo;          // 记录常驻池编号

            const int cnt[4] = {cnt7, cnt6, cnt5, cnt4};
            vector<string> seenInPool;                      // 同一卡池内查重
            for(short k = 0; k < 4; k++)
            {
                short star = (short)(7 - k);                // 7=6星UP，其余与星级一致
                for(int idx4 = 0; idx4 < cnt[k]; idx4++)
                {
                    string name;
                    if(!(INPUT >> name))
                    {
                        system("cls");
                        cout << "请检查 files/VersionsAndPools.txt 第 " << idx + 1 << " 条版本记录的第 " << idx2 + 1
                             << " 条卡池记录（角色列表数量不足 " << cnt[k] << " 个）！\n";
                        Version.clear(); VersionId.clear();
                        return false;
                    }
                    map<string,int>::iterator it = CharacterId.find(name);
                    if(it == CharacterId.end())             // 必须与角色表一致
                    {
                        system("cls");
                        cout << "请检查 files/VersionsAndPools.txt 第 " << idx + 1 << " 条版本记录的第 " << idx2 + 1
                             << " 条卡池记录（角色 \"" << name << "\" 未在 Character.txt 中登记）！\n";
                        Version.clear(); VersionId.clear();
                        return false;
                    }
                    short realStar = AllCharacterList[it->second].star;
                    short needStar = (star == 7 ? 6 : star);
                    if(realStar != needStar)
                    {
                        system("cls");
                        cout << "请检查 files/VersionsAndPools.txt 第 " << idx + 1 << " 条版本记录的第 " << idx2 + 1
                             << " 条卡池记录（角色 \"" << name << "\" 放在 " << star << " 星档，但角色表里是 "
                             << realStar << " 星）！\n";
                        Version.clear(); VersionId.clear();
                        return false;
                    }
                    if(find(seenInPool.begin(), seenInPool.end(), name) != seenInPool.end())
                    {
                        system("cls");
                        cout << "请检查 files/VersionsAndPools.txt 第 " << idx + 1 << " 条版本记录的第 " << idx2 + 1
                             << " 条卡池记录（角色 \"" << name << "\" 重复出现）！\n";
                        Version.clear(); VersionId.clear();
                        return false;
                    }
                    seenInPool.push_back(name);
                    v.Pool[idx2].Character[star].push_back(name);
                    AppearedPools[name].push_back(poolNo);
                }
            }
        }
        Version.push_back(v);
        VersionId[s1] = (int)Version.size() - 1;
    }

    string extra;
    if(INPUT >> extra)              // 首行版本数小于实际内容
    {
        system("cls");
        cout << "请检查 files/VersionsAndPools.txt 首行版本数量(" << n << ")与实际内容不符！\n";
        Version.clear(); VersionId.clear();
        return false;
    }

    // 交叉校验：角色表的"首次出现卡池编号"
    // 规则：-1 = 常驻池（必须出现在常驻池中）；-2 = 不属于任何卡池（不得出现在任何卡池中）；
    //       1~卡池总数 = 必须是该角色实际出现过的卡池编号（不要求是最早的那个）
    for(size_t i = 0; i < AllCharacterList.size(); i++)
    {
        const CHARACTER& c = AllCharacterList[i];
        if(c.FirstAppearPool == 0 || c.FirstAppearPool < -2 || c.FirstAppearPool > poolNo)
        {
            system("cls");
            cout << "请检查 files/Character.txt 角色 \"" << c.Chinese << "\" 的首次出现卡池编号 "
                 << c.FirstAppearPool << " 不合法（-1=常驻池，-2=不属于任何卡池，或 1~" << poolNo << "）！\n";
            Version.clear(); VersionId.clear();
            return false;
        }
        map<string,vector<int> >::iterator it = AppearedPools.find(c.Chinese);
        if(c.FirstAppearPool == -2)                  // -2：不属于任何卡池
        {
            if(it != AppearedPools.end())
            {
                system("cls");
                cout << "请检查文件一致性：角色 \"" << c.Chinese << "\" 登记为 -2（不属于任何卡池），但它出现在这些卡池中：";
                for(size_t k = 0; k < it->second.size(); k++)
                    cout << it->second[k] << (k + 1 < it->second.size() ? "、" : "。");
                cout << '\n';
                Version.clear(); VersionId.clear();
                return false;
            }
        }
        else if(c.FirstAppearPool == -1)             // -1：常驻池
        {
            if(standardPoolNo == 0)
            {
                system("cls");
                cout << "请检查文件一致性：角色 \"" << c.Chinese << "\" 登记为 -1（常驻池），但卡池文件里没有常驻池！\n";
                Version.clear(); VersionId.clear();
                return false;
            }
            bool inStd = false;
            if(it != AppearedPools.end())
                for(size_t k = 0; k < it->second.size(); k++)
                    if(it->second[k] == standardPoolNo) inStd = true;
            if(!inStd)
            {
                system("cls");
                cout << "请检查文件一致性：角色 \"" << c.Chinese << "\" 登记为 -1（常驻池），但不在常驻池（编号 "
                     << standardPoolNo << "）中！\n";
                Version.clear(); VersionId.clear();
                return false;
            }
        }
        else if(it != AppearedPools.end())           // 普通编号：必须是它出现过的卡池
        {
            bool found = false;
            for(size_t k = 0; k < it->second.size(); k++)
                if(it->second[k] == c.FirstAppearPool) found = true;
            if(!found)
            {
                system("cls");
                cout << "请检查文件一致性：角色 \"" << c.Chinese << "\" 登记的首次出现卡池编号是 "
                     << c.FirstAppearPool << "，但该角色只出现在这些卡池：";
                for(size_t k = 0; k < it->second.size(); k++)
                    cout << it->second[k] << (k + 1 < it->second.size() ? "、" : "。");
                cout << '\n';
                Version.clear(); VersionId.clear();
                return false;
            }
        }
    }
    return true;
}

// 判断一段字节是否为合法 UTF-8（用于提示“文件被存成 GBK”这类编码问题）
bool IsUtf8(const string& s)
{
    size_t i = 0;
    while(i < s.size())
    {
        unsigned char c = (unsigned char)s[i];
        size_t n = 0;
        if(c < 0x80) n = 0;
        else if((c & 0xE0) == 0xC0) n = 1;
        else if((c & 0xF0) == 0xE0) n = 2;
        else if((c & 0xF8) == 0xF0) n = 3;
        else return false;
        for(size_t k = 1; k <= n; k++)
            if(i + k >= s.size() || ((unsigned char)s[i + k] & 0xC0) != 0x80)
                return false;
        i += n + 1;
    }
    return true;
}

bool ReadHistory()                   // 读取历史记录（History.txt 每行：版本号 卡池名 角色名 星级）
{
    while(!GachaHistory.empty())     // 防止多次读取导致重复
        GachaHistory.pop();
    CharacterCnt.clear();            // 重新统计，避免重复调用时数量翻倍

    ifstream INPUT(GetDataPath("files\\History.txt"), ios::binary);
    if(!INPUT.is_open())             // 首次运行没有历史文件属于正常情况，按 0 条处理
        return true;

    // 一次性读入整个文件（二进制方式，便于做编码检查）
    string content((istreambuf_iterator<char>(INPUT)), istreambuf_iterator<char>());
    INPUT.close();

    // 去掉 UTF-8 BOM
    if(content.size() >= 3 && (unsigned char)content[0] == 0xEF &&
       (unsigned char)content[1] == 0xBB && (unsigned char)content[2] == 0xBF)
        content = content.substr(3);

    // 编码检查：数据文件统一为 UTF-8；GBK 存法会让角色名/卡池名对不上
    if(!IsUtf8(content))
    {
        system("cls");
        cout << "请检查 files/History.txt 的编码：当前不是 UTF-8（很可能是 GBK），请用 UTF-8 重新保存！\n";
        return false;
    }

    istringstream ss(content);
    queue<HISTORY> parsed;           // 先读到临时队列，全部通过校验后再一次性生效
    int recordCnt = 0;
    while(true)
    {
        string s1, s2, s3;
        short i1 = 0;
        if(!(ss >> s1))              // 正常读完
            break;
        if(!(ss >> s2) || !(ss >> s3) || !(ss >> i1))
        {
            system("cls");
            cout << "请检查 files/History.txt 第 " << recordCnt + 1 << " 条记录（字段不足或类型不符）！\n";
            return false;
        }
        recordCnt++;

        // 1) 版本号必须已登记
        map<string,int>::iterator vit = VersionId.find(s1);
        if(vit == VersionId.end())
        {
            system("cls");
            cout << "请检查 files/History.txt 第 " << recordCnt << " 条记录（版本号 \"" << s1 << "\" 不存在）！\n";
            return false;
        }
        // 2) 卡池名必须是该版本下的卡池
        VERSION& ver = Version[vit->second];
        VERSION::POOL* pool = NULL;
        for(size_t k = 0; k < ver.Pool.size(); k++)
            if(ver.Pool[k].Name == s2) pool = &ver.Pool[k];
        if(pool == NULL)
        {
            system("cls");
            cout << "请检查 files/History.txt 第 " << recordCnt << " 条记录（版本 " << s1
                 << " 下没有卡池 \"" << s2 << "\"）！\n";
            return false;
        }
        // 3) 角色必须已登记
        map<string,int>::iterator cit = CharacterId.find(s3);
        if(cit == CharacterId.end())
        {
            system("cls");
            cout << "请检查 files/History.txt 第 " << recordCnt << " 条记录（角色 \"" << s3 << "\" 未在 Character.txt 中登记）！\n";
            return false;
        }
        // 4) 星级：4/5/6；写 7 表示“6星UP”（与卡池档位一致）
        if(i1 < 4 || i1 > 7)
        {
            system("cls");
            cout << "请检查 files/History.txt 第 " << recordCnt << " 条记录（星级 " << i1 << " 不合法，应为 4/5/6，或 7 表示6星UP）！\n";
            return false;
        }
        short realStar = AllCharacterList[cit->second].star;
        short needStar = (i1 == 7 ? 6 : i1);
        if(needStar != realStar)
        {
            system("cls");
            cout << "请检查 files/History.txt 第 " << recordCnt << " 条记录（角色 \"" << s3 << "\" 的星级应为 "
                 << realStar << (realStar == 6 ? "（6星UP 可写 7）" : "") << "，但记录里是 " << i1 << "）！\n";
            return false;
        }
        // 5) 该角色必须出现在该卡池中
        bool inPool = false;
        for(short st = 7; st >= 4; st--)
            for(size_t k = 0; k < pool->Character[st].size(); k++)
                if(pool->Character[st][k] == s3) inPool = true;
        if(!inPool)
        {
            system("cls");
            cout << "请检查 files/History.txt 第 " << recordCnt << " 条记录（角色 \"" << s3
                 << "\" 不在卡池 \"" << s2 << "\" 中）！\n";
            return false;
        }

        HISTORY h;
        h.Version = s1;
        h.Pool = s2;
        h.CharacterName = s3;
        h.star = i1;
        parsed.push(h);
        CharacterCnt[h.CharacterName]++;
    }
    GachaHistory = parsed;           // 全部合法才写入
    return true;
}

void SaveHistory()                   // 保存历史记录
{
    ofstream OUTPUT(GetDataPath("files\\History.txt"),ios::app);
    while(!GachaHistory.empty())
    {
        OUTPUT << GachaHistory.front().Version << ' ';
        OUTPUT << GachaHistory.front().Pool <<' ';
        OUTPUT << GachaHistory.front().CharacterName <<' ';
        OUTPUT << GachaHistory.front().star <<'\n';
        GachaHistory.pop();
    }
}

void SaveSource()                    // 保存嵌晶玉、武库配额、寻访情报书与特殊调用凭证
{
    ofstream OUTPUT(GetDataPath("files\\Source.txt"));
    if(!OUTPUT.is_open())
    {
        system("cls");
        cout << "无法写入 files/Source.txt，资源未能保存！\n";
        system("pause");
        return;
    }
    OUTPUT << Oroberyl << ' ' << ArsenalTicket << ' ' << HeadHuntingDossier << '\n';
    // 只保存已发放过凭证的卡池：名称为空表示还没有，写空名会破坏文件格式
    for(size_t i = 0; i < Version.size(); i++)
    {
        for(size_t j = 0; j < Version[i].Pool.size(); j++)
        {
            VERSION::POOL& p = Version[i].Pool[j];
            if(p.PoolType != 3) continue;                    // 仅重构寻访（类型3）有特殊凭证
            if(p.SpecialThing.name.empty() || p.SpecialThing.Cnt <= 0) continue;   // 未获得过就不写
            OUTPUT << Version[i].Id << ' ' << p.Name << ' '
                   << p.SpecialThing.name << ' ' << p.SpecialThing.Cnt << '\n';
        }
    }
    return;
}

bool ReadSource()                    // 读取嵌晶玉、武库配额、特殊调用凭证、寻访情报书
{
    Oroberyl = 0;
    ArsenalTicket = 0;
    HeadHuntingDossier = 0;
    ifstream INPUT(GetDataPath("files\\Source.txt"), ios::binary);
    if(!INPUT.is_open())             // 首次运行没有存档文件属于正常情况
        return true;

    string content((istreambuf_iterator<char>(INPUT)), istreambuf_iterator<char>());
    INPUT.close();
    if(content.size() >= 3 && (unsigned char)content[0] == 0xEF &&
       (unsigned char)content[1] == 0xBB && (unsigned char)content[2] == 0xBF)
        content = content.substr(3);
    if(!IsUtf8(content))
    {
        system("cls");
        cout << "请检查 files/Source.txt 的编码：当前不是 UTF-8，请用 UTF-8 重新保存！\n";
        return false;
    }

    // 空文件（或只有空白）视为还没有存档
    bool blank = true;
    for(size_t i = 0; i < content.size(); i++)
        if(!isspace((unsigned char)content[i])) { blank = false; break; }
    if(blank)
        return true;

    istringstream ss(content);
    // 首行：嵌晶玉 武库配额 寻访情报书
    if(!(ss >> Oroberyl) || !(ss >> ArsenalTicket) || !(ss >> HeadHuntingDossier))
    {
        system("cls");
        cout << "请检查 files/Source.txt 首行（应为：嵌晶玉 武库配额 寻访情报书）！\n";
        return false;
    }
    if(Oroberyl < 0 || ArsenalTicket < 0 || HeadHuntingDossier < 0)
    {
        system("cls");
        cout << "请检查 files/Source.txt 首行：资源数量不能为负数！\n";
        return false;
    }

    int recordCnt = 0;
    while(true)
    {
        string s1, s2, s3;
        int i1 = 0;
        if(!(ss >> s1))              // 正常读完
            break;
        if(!(ss >> s2) || !(ss >> s3) || !(ss >> i1))
        {
            system("cls");
            cout << "请检查 files/Source.txt 第 " << recordCnt + 1
                 << " 条特殊凭证记录（应为：版本号 卡池名 凭证名 数量）！\n";
            return false;
        }
        recordCnt++;

        // 1) 版本号必须已登记
        map<string,int>::iterator vit = VersionId.find(s1);
        if(vit == VersionId.end())
        {
            system("cls");
            cout << "请检查 files/Source.txt 第 " << recordCnt << " 条特殊凭证记录（版本号 \"" << s1 << "\" 不存在）！\n";
            return false;
        }
        // 2) 卡池必须是该版本下的卡池
        VERSION& ver = Version[vit->second];
        map<string,int>::iterator pit = ver.PoolId.find(s2);
        if(pit == ver.PoolId.end())
        {
            system("cls");
            cout << "请检查 files/Source.txt 第 " << recordCnt << " 条特殊凭证记录（版本 " << s1
                 << " 下没有卡池 \"" << s2 << "\"）！\n";
            return false;
        }
        // 3) 只有类型 3（重构寻访）才有特殊调用凭证
        VERSION::POOL& pool = ver.Pool[pit->second];
        if(pool.PoolType != 3)
        {
            system("cls");
            cout << "请检查 files/Source.txt 第 " << recordCnt << " 条特殊凭证记录（卡池 \"" << s2
                 << "\" 的类型是 " << pool.PoolType << "，只有类型 3 才有特殊调用凭证）！\n";
            return false;
        }
        // 4) 数量不能为负
        if(i1 < 0)
        {
            system("cls");
            cout << "请检查 files/Source.txt 第 " << recordCnt << " 条特殊凭证记录（数量不能为负数）！\n";
            return false;
        }

        pool.SpecialThing.name = s3;
        pool.SpecialThing.Cnt = i1;
    }
    return true;
}

// ======信息读入与保存 结束======

// ======输出与工具函数 开始======

// 设置当前输出颜色：7/6星橙色、5星黄色、4星紫色
void SetStarColor(short star)
{
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    if(star >= 6) SetConsoleTextAttribute(hConsole, 6);        // 暗黄（橙色）
    else if(star == 5) SetConsoleTextAttribute(hConsole, 14);  // 亮黄
    else SetConsoleTextAttribute(hConsole, 13);                // 亮紫
}

void ResetColor()                    // 恢复默认颜色
{
    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), 7);
}

// 以 exe 所在目录为基准拼路径（避免从别的目录启动时找不到文件）
string GetDataPath(const string& file)
{
    char exePath[MAX_PATH] = {0};
    GetModuleFileNameA(NULL, exePath, MAX_PATH);
    string p = exePath;
    size_t pos = p.find_last_of("\\/");
    if(pos != string::npos) p = p.substr(0, pos + 1);
    return p + file;
}

string GetImagePath(const string& english)   // 立绘路径
{
    string png = GetDataPath("CharacterImages\\" + english + ".png");
    if(GetFileAttributesA(png.c_str()) != INVALID_FILE_ATTRIBUTES)
        return png;
    return GetDataPath("CharacterImages\\" + english + ".jpg");
}

// 计算字符串的显示宽度：UTF-8 下 ASCII 占 1 列，中文/全角占 2 列
int DisplayWidth(const string& s)
{
    int w = 0;
    for(size_t i = 0; i < s.size();)
    {
        unsigned char c = (unsigned char)s[i];
        int len = 1;
        if(c < 0x80) len = 1;
        else if((c & 0xE0) == 0xC0) len = 2;
        else if((c & 0xF0) == 0xE0) len = 3;
        else if((c & 0xF8) == 0xF0) len = 4;
        w += (len >= 3) ? 2 : 1;
        i += len;
    }
    return w;
}

// 右侧补空格到指定显示宽度（按列对齐用）
string PadToWidth(const string& s, int width)
{
    int w = DisplayWidth(s);
    if(w >= width) return s;
    return s + string(width - w, (char)0x20);
}

// 从目标星级开始找一档非空的（本池该档没人时向上/向下找最近的），避免 rand()%0
short PickTier(const VERSION::POOL& p, short want)
{
    if(want >= 4 && want <= 7 && p.CharacterCnt[want] > 0) return want;
    for(short d = 1; d <= 3; d++)
    {
        if(want + d <= 7 && p.CharacterCnt[want + d] > 0) return (short)(want + d);
        if(want - d >= 4 && p.CharacterCnt[want - d] > 0) return (short)(want - d);
    }
    return 4;
}

// ======输出与工具函数 结束======

// ======抽卡主要函数 开始======

// 抽卡结果项：type 0=抽卡结果 1=消息
struct PULLITEM
{
    int type;        // 0=抽卡结果，1=消息
    short star;      // type==0 时的星级档（7=6星UP）
    string name;     // type==0 时的角色名
    string text;     // 显示文本
};

// 执行一批抽卡（不负责输出，控制台与 GUI 共用）：按顺序返回抽卡结果与消息
vector<PULLITEM> DoPulls(VERSION::POOL& NowPool,int &SmallBaseLine,int &BigBaseLine,int &Star5BaseLine,int RequireCnt)
{
    vector<PULLITEM> out;
    int GachaCnt = 0;        // 本次抽卡次数
    int FreeLeft = 0;        // 剩余免费次数（加急招募）
    auto PushMsg = [&out](const string& text)
    {
        PULLITEM msg; msg.type = 1; msg.star = 0; msg.text = text;
        out.push_back(msg);
    };

    while(RequireCnt--)
    {
        GachaCnt++;
        bool Paid = (FreeLeft == 0);          // 免费十连期间：不花钱、不计保底、不计累计次数
        if(Paid)
        {
            BigBaseLine--;
            SmallBaseLine--;
            Star5BaseLine--;
            NowPool.PullCount++;
            Oroberyl += 500;                  // 每抽 500 嵌晶玉（记录累计消耗）
        }
        else
            FreeLeft--;

        // 1、里程碑奖励（常驻池没有）：30 次加急招募、60 次寻访情报书
        if(Paid && NowPool.PoolType != 2)
        {
            if(NowPool.PullCount == 30 && !NowPool.FreeGacha)
            {
                NowPool.FreeGacha = true;
                RequireCnt += 10;
                FreeLeft += 10;
                PushMsg("累计寻访达 30 次，获得【加急招募】10 次（免费，不计保底与消耗）");
            }
            else if(NowPool.PullCount == 60 && !NowPool.HeadHuntingDossier)
            {
                NowPool.HeadHuntingDossier = true;
                HeadHuntingDossier++;
                PushMsg("累计寻访达 60 次，获得【寻访情报书】×1");
            }
        }

        // 2、概率（‰）：6星 8，5星 80，4星 912；软保底第 66 抽起每抽 +50，80 抽硬保底
        int gain = (SmallBaseLine < 15) ? (15 - SmallBaseLine) * 50 : 0;   // 第 66 抽起 +5%/抽
        if(gain > 900) gain = 900;
        int six = 8 + gain;                                 // 6星总概率
        int up = (NowPool.PoolType == 2) ? 0 : six / 2;     // 常驻池无 UP；UP 占 6 星的一半
        int sixStd = six - up;
        int four = 912 - gain;                              // 4星吸收软保底增量（5星固定 8%）
        if(four < 0) four = 0;

        short StarResult;
        int r = rand()%1000 + 1;
        if(r <= up) StarResult = 7;
        else if(r <= up + sixStd) StarResult = 6;
        else if(r > 1000 - four) StarResult = 4;
        else StarResult = 5;

        // 3、角色井：120/240 抽（每个卡池）
        if(Paid && BigBaseLine == 0 && NowPool.PoolType != 2)
        {
            if(NowPool.FirstUp)
                StarResult = 7;
            else
            {
                if(NowPool.PoolType == 3)
                {
                    NowPool.SpecialThing.Cnt++;
                    PushMsg("触发一次【" + NowPool.SpecialThing.name + "】赠礼！");
                }
                else
                {
                    CharacterCnt[NowPool.Character[7][0]]++;
                    PushMsg("触发一次" + NowPool.Character[7][0] + "的信物赠礼！");
                }
            }
            NowPool.FirstUp = false;      // 首个井只给一次 UP，之后改为发信物/凭证
            BigBaseLine = 240;
            SmallBaseLine = 80;
            Star5BaseLine = 10;
        }

        // 4、6星硬保底：80 抽必得（UP 池五五开）
        if(Paid && SmallBaseLine == 0 && StarResult < 6)
            StarResult = (NowPool.PoolType == 2) ? 6 : (rand()%2 == 0 ? 6 : 7);

        // 5、5星保底：10 抽内必得 5 星及以上
        if(Paid && StarResult == 4 && Star5BaseLine <= 0)
            StarResult = 5;

        // 6、结算保底计数
        if(StarResult >= 6) SmallBaseLine = 80;
        if(StarResult >= 5) Star5BaseLine = 10;

        // 7、判断角色（目标档位为空时改挑最近的非空档，避免除以 0）
        short tier = PickTier(NowPool, StarResult);
        string ch = NowPool.Character[tier][(rand()%NowPool.CharacterCnt[tier])];

        // 8、武库配额：每获得 1 名干员 6星2000、5星200、4星20
        ArsenalTicket += (tier >= 6) ? 2000 : (tier == 5 ? 200 : 20);

        PULLITEM res;
        res.type = 0;
        res.star = tier;
        res.name = ch;
        res.text = "第 " + to_string(GachaCnt) + " 抽：" + ch + " " + to_string(tier) + "星";
        out.push_back(res);
    }
    return out;
}

// 控制台版：执行抽卡并打印结果（GUI 版直接调用 DoPulls）
void DealGacha(int RequireVersionId,VERSION::POOL& NowPool,int &SmallBaseLine,int &BigBaseLine,int &Star5BaseLine,int RequireCnt)
{
    vector<PULLITEM> items = DoPulls(NowPool,SmallBaseLine,BigBaseLine,Star5BaseLine,RequireCnt);
    for(size_t i = 0; i < items.size(); i++)
    {
        if(items[i].type == 1)
        {
            cout << items[i].text << '\n';
            continue;
        }
        SetStarColor(items[i].star);
        cout << items[i].text << '\n';
        ResetColor();
        GachaHistory.push({Version[RequireVersionId].Id,NowPool.Name,items[i].name,items[i].star});
    }
    SaveHistory();
    SaveSource();          // 抽卡过程中即累加并写回 Source.txt（嵌晶玉/武库配额/情报书/特殊凭证）
    cout << "累计消耗嵌晶玉 " << Oroberyl
         << "    累计武库配额 " << ArsenalTicket
         << "    寻访情报书 " << HeadHuntingDossier;
    if(NowPool.PoolType == 3 && !NowPool.SpecialThing.name.empty())
        cout << "    " << NowPool.SpecialThing.name << " " << NowPool.SpecialThing.Cnt;
    cout << '\n';
    system("pause");
    system("cls");
}

void GachaMain()
{
    system("cls");
    // 1、获取版本
    int RequireVersionId = 0;// 需求版本在 Version 中的下标
    do
    {
        cout << PadToWidth("序号",6) << PadToWidth("版本号",10)
             << PadToWidth("版本名",24) << PadToWidth("时间",26) << "卡池数量\n";
        for(size_t i = 0;i < Version.size();i++)
        {
            VERSION v = Version[i];
            cout << PadToWidth(to_string((int)i),6) << PadToWidth(v.Id,10)
                 << PadToWidth(v.Name,24) << PadToWidth(v.Time,26) << v.Pool.size() <<'\n';
        }
        cout <<"输入序号：（输入666返回主界面）";
        cin >> RequireVersionId;
        if(RequireVersionId == 666)
        {
            system("cls");
            return;
        }
        if(RequireVersionId < 0 || RequireVersionId >= (int)Version.size())
        {
            cout << "\n输入有误！\n";
            Sleep(2000);
            system("cls");
            continue;
        }
        break;
    }while(true);
    system("cls");

    // 2、获取卡池
    int RequirePoolId = 0;// 需求卡池在其对应的版本卡池列表的下标
    cout << PadToWidth("序号",6) << PadToWidth("卡池名",24)
         << PadToWidth("时间",26) << "卡池类型\n";
    do
    {
        for(size_t i = 0;i < Version[RequireVersionId].Pool.size();i++)
        {
            VERSION::POOL p = Version[RequireVersionId].Pool[i];
            cout << PadToWidth(to_string((int)i),6) << PadToWidth(p.Name,24)
                 << PadToWidth(p.Time,26) << p.PoolType <<'\n';
            cout <<"UP角色：\n";
            for(string c : p.Character[7]) cout <<"    "<< c <<'\n';
        }
        cout <<"输入序号：（输入666返回主界面）";
        cin >> RequirePoolId;
        if(RequirePoolId == 666)
        {
            system("cls");
            return;
        }
        if(RequirePoolId < 0 || RequirePoolId >= (int)Version[RequireVersionId].Pool.size())
        {
            cout << "\n输入有误！\n";
            Sleep(2000);
            system("cls");
            continue;
        }
        break;
    } while (true);
    system("cls");

    // 3、处理抽卡（用引用，保证免费十连/情报书/首次UP 等标记即时生效）
    VERSION::POOL& p = Version[RequireVersionId].Pool[RequirePoolId];
    int SmallBaseLine = 80;
    int BigBaseLine = (p.FirstUp?120:240);
    int Star5BaseLine = 10;
    int RequireCnt;
    while(true)
    {
        do
        {
            cout  <<"版本： "<< p.VersionId <<'\n'<<"     "<< Version[RequireVersionId].Name <<'\n'
                <<"卡池： "<< p.Name <<'\n'
                <<"时间： "<< p.Time <<'\n'
                <<"角色列表：\n";
            for(int i = 7;i >= 4;i--)
            {
                SetStarColor((short)i);
                if(i == 7) cout <<"6 星UP：\n";
                else if(i == 6) cout <<"6星常驻：\n";
                else cout << i <<" 星：\n";
                for(string s : p.Character[i]) cout <<"    "<< s <<'\n';
                ResetColor();
            }
            cout <<"输入单次抽取的次数（1~100，输入666返回主界面）：";
            cin >> RequireCnt;
            if(RequireCnt == 666)
            {
                system("cls");
                return;
            }
            if(RequireCnt < 1 || RequireCnt > 100)
            {
                cout <<"\n输入有误!\n";
                Sleep(2000);
                system("cls");
                continue;
            }
            break;
        }while(true);
        DealGacha(RequireVersionId,p,SmallBaseLine,BigBaseLine,Star5BaseLine,RequireCnt);
    }
    system("cls");
}

void ShowOwned()
{
    system("cls");
    ReadHistory();
    ReadSource();
    while(!GachaHistory.empty()) GachaHistory.pop();   // 只用于统计，读完清空，避免之后被重复写回历史文件
    cout << "已获得角色 ：\n";
    bool HaveCharacter = false;
    for(CHARACTER character : AllCharacterList)
    {
        string chinese = character.Chinese;
        int star = character.star;
        if(CharacterCnt[chinese] > 0)
        {
            HaveCharacter = true;
            SetStarColor((short)star);
            cout << star <<"星 ："<< chinese <<" ： " << CharacterCnt[chinese]<<" 个\n";
            ResetColor();
        }
    }
    if(!HaveCharacter) cout <<"暂无\n";

    // 特殊调用凭证（仅类型 3 的卡池发放过才显示）：版本号 版本名 卡池名 凭证名 数量
    bool HaveSpecial = false;
    for(size_t i = 0; i < Version.size(); i++)
    {
        for(size_t j = 0; j < Version[i].Pool.size(); j++)
        {
            VERSION::POOL& p = Version[i].Pool[j];
            if(p.PoolType != 3 || p.SpecialThing.name.empty()) continue;
            if(!HaveSpecial)
            {
                cout << "\n特殊调用凭证：\n";
                HaveSpecial = true;
            }
            cout << Version[i].Id << ' ' << Version[i].Name << ' ' << p.Name << ' '
                 << p.SpecialThing.name << ' ' << p.SpecialThing.Cnt << '\n';
        }
    }
    if(!HaveSpecial) cout << "\n特殊调用凭证：暂无\n";
    cout <<"共用 "<< Oroberyl <<" 嵌晶玉\n";
    cout <<"相当于 ";
    cout << fixed << setprecision(4) << (double)Oroberyl/75.0;
    cout <<" 衍制源石\n";
    cout <<"获得 "<< ArsenalTicket <<" 武库配额\n";
    cout <<"获得 "<< HeadHuntingDossier <<" 寻访情报书\n";
    system("pause");
    system("cls");
}

void Statement()
{
    system("cls");
    cout <<"本软件制作者：爱写作业的好汉（https://space.bilibili.com/3546375050496178）\n";
    cout <<"关于《明日方舟：终末地》的一切权利归鹰角网络所有，侵权必删！\n";
    cout <<"本工具：卡池信息来源于https://end.canmoe.com/zh-CN/banner-calendar \n干员介绍连接至https://www.fz.wiki/wiki/%E5%B9%B2%E5%91%98\n";
    cout <<"本工具无任何版权，侵权必删！\n";
    system("pause");
}

// 角色图鉴：按星级列出全部角色，输入序号打开对应立绘（移植自旧版 ShowCharacterIllustration）
void ShowCharacterIllustration()
{
    while(true)
    {
        system("cls");
        cout << "角色图鉴（选择角色查看立绘，输入666返回）\n\n";
        int idx = 0;
        for(CHARACTER& c : AllCharacterList)
        {
            idx++;
            SetStarColor(c.star);
            cout << idx << ". " << c.Chinese << ' ' << c.English << "  " << c.star << "星  " << c.WebSite << '\n';
            ResetColor();
        }
        cout << "\n请输入序号：";
        int choice = 0;
        cin >> choice;
        if(choice == 666) return;
        if(choice < 1 || choice > (int)AllCharacterList.size())
        {
            cout << "序号无效\n";
            system("pause");
            continue;
        }
        CHARACTER& c = AllCharacterList[choice - 1];
        if(c.English == "none")                 // 未收录立绘
        {
            cout << "（该角色暂未收录立绘：在 CharacterImages 中添加图片，并在 Character.txt 里填写对应英文名即可）\n";
            system("pause");
            continue;
        }
        string filename = GetImagePath(c.English);
        DWORD attr = GetFileAttributesA(filename.c_str());
        if(attr == INVALID_FILE_ATTRIBUTES)
        {
            cout << "图片不存在：" << filename << "\n请确认 CharacterImages 文件夹与 exe 放在同一目录下。\n";
            system("pause");
            continue;
        }
        HINSTANCE ret = ShellExecuteA(NULL, "open", filename.c_str(), NULL, NULL, SW_SHOWNORMAL);
        if((INT_PTR)ret <= 32)
        {
            cout << "无法打开文件 " << filename << "（错误代码 " << (INT_PTR)ret << "）\n";
            if((INT_PTR)ret == 5)
                cout << "错误代码5：访问被拒绝。常见原因：图片被其他程序占用、被杀毒软件拦截，或被系统安全策略限制。\n";
            else if((INT_PTR)ret == 2 || (INT_PTR)ret == 3)
                cout << "错误代码" << (INT_PTR)ret << "：找不到文件或路径。\n";
            else if((INT_PTR)ret == 31)
                cout << "错误代码31：该文件类型没有关联的打开程序。\n";
            system("pause");
        }
    }
}

void ShowHistory() // 展示历史记录
{
    system("cls");
    cout <<"星级     角色名     版本     卡池名\n";
    while(!GachaHistory.empty())
    {
        HISTORY his = GachaHistory.front();
        GachaHistory.pop();
        SetStarColor(his.star);
        cout << his.star <<"星 "<< his.CharacterName <<' '<< his.Version <<' '<< his.Pool <<'\n';
        ResetColor();
    }
    system("pause");
    system("cls");
}

void MAIN()
{
    srand(time(0));
    do
    {
        system("cls");
        short act;
        cout << "终末地抽卡模拟器\n"
             << "输入1，进入抽卡\n"
             << "输入2，查看声明\n"
             << "输入3，查看已获得角色\n"
             << "输入4，角色图鉴\n"
             << "输入5，历史记录\n"
             << "输入666，退出：";
        cin >> act;
        if(act == 1)
            GachaMain();
        else if(act == 2)
            Statement();
        else if(act == 3)
            ShowOwned();
        else if(act == 4)
            ShowCharacterIllustration();
        else if(act == 5)
        {
            ReadHistory();
            ShowHistory();
        }
        else if(act == 666)
            return;
        else
        {
            system("cls");
            cout <<"\n输入有误，请重新输入：";
            Sleep(1000);
        }
    }while(true);
}

// ======抽卡主要函数 结束======

// ======主函数 开始======

int main()
{
    system("chcp 65001>nul");
    if(!ReadCharacterList())                // 读取角色表（失败时已打印具体原因）
    {
        system("pause");
        return 0;
    }
    if(!ReadVersionsAndPools())             // 读取版本与卡池（内部含交叉校验）
    {
        system("pause");
        return 0;
    }
    if(!ReadSource())                       // 读取资源存档（嵌晶玉/武库配额/情报书/特殊凭证）
    {
        system("pause");
        return 0;
    }

    // 读取结果摘要（调试用，后续可替换为界面）
    int poolCnt = 0;
    for(size_t i = 0; i < Version.size(); i++)
        poolCnt += (int)Version[i].Pool.size();
    cout << "读取完成：角色 " << AllCharacterList.size()
         << " 名，版本 " << Version.size()
         << " 个，卡池 " << poolCnt << " 个\n";

    // 历史记录（ReadHistory 内部需要版本/卡池/角色数据，故放在后面读取）
    if(!ReadHistory())
    {
        system("pause");
        return 0;
    }
    cout << "历史记录 " << GachaHistory.size() << " 条：\n";
    if(GachaHistory.empty())
        cout << "  （暂无记录）\n";
    else
    {
        queue<HISTORY> tmpQ = GachaHistory;     // 拷贝一份遍历，不破坏原队列
        int no = 0;
        while(!tmpQ.empty())
        {
            HISTORY& h = tmpQ.front();
            string starText = "6星UP";
            if(h.star != 7) starText = to_string(h.star) + "星";   // 7 表示6星UP
            SetStarColor(h.star);
            cout << "  " << ++no << ". " << h.Version << " " << h.Pool << " "
                 << h.CharacterName << "（" << starText << "）\n";
            ResetColor();
            tmpQ.pop();
        }
    }

    for(size_t i = 0; i < Version.size(); i++)
    {
        cout << Version[i].Id << " " << Version[i].Name << "（" << Version[i].Time << "）：\n";
        for(size_t j = 0; j < Version[i].Pool.size(); j++)
        {
            VERSION::POOL& p = Version[i].Pool[j];
            cout << "  " << p.Name << "[" << p.PoolType << "]（" << p.Time << "）\n";
            // 按星级依次输出该卡池的角色（7=6星UP，6/5/4 为对应星级）
            for(short idx3 = 7; idx3 >= 4; idx3--)
            {
                if(p.CharacterCnt[idx3] <= 0)
                    continue;
                SetStarColor(idx3);
                cout << "      【" << idx3 << "星" << (idx3 == 7 ? "（UP）" : "") << " "
                     << p.CharacterCnt[idx3] << "】";
                for(size_t k = 0; k < p.Character[idx3].size(); k++)
                    cout << p.Character[idx3][k] << ' ';
                cout << '\n';
                ResetColor();
            }
        }
    }
    system("pause");
    system("cls");
    while(!GachaHistory.empty()) GachaHistory.pop();
    CharacterCnt.clear();
    MAIN();
    SaveSource();                           // 退出时保存资源与特殊凭证
    return 0;
}

// ======主函数 结束======