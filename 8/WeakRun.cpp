// WeakRun.cpp : 此文件包含 "main" 函数。程序执行将在此处开始并结束。
//

#include <iostream>


#include <Windows.h>
#include <sddl.h>
#include <UserEnv.h>
#include <MIC.h>
void exceptionBreak() {
    getchar();
}
#include <io.h>
#include <fcntl.h>

#include <Windows.h>
#include <sddl.h>
#include <stdio.h>
#include <vector>

#pragma comment(lib, "Advapi32.lib")

static void Error(const wchar_t* name)
{
    DWORD err = GetLastError();

    std::wcerr << name
        << L" failed: "
        << err
        << std::endl;
}
void ShowPrivileges(HANDLE hToken)
{
    DWORD size = 0;

    GetTokenInformation(
        hToken,
        TokenPrivileges,
        nullptr,
        0,
        &size
    );

    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER)
    {
        wprintf(L"GetTokenInformation: %lu\n", GetLastError());
        return;
    }

    std::vector<BYTE> buffer(size);

    if (!GetTokenInformation(
        hToken,
        TokenPrivileges,
        buffer.data(),
        size,
        &size))
    {
        wprintf(L"GetTokenInformation: %lu\n", GetLastError());
        return;
    }

    auto privileges =
        reinterpret_cast<TOKEN_PRIVILEGES*>(buffer.data());

    wprintf(L"Privilege数量: %lu\n\n",
        privileges->PrivilegeCount);

    for (DWORD i = 0; i < privileges->PrivilegeCount; i++)
    {
        auto& item = privileges->Privileges[i];

        WCHAR name[256] = {};
        DWORD nameLength = _countof(name);

        if (!LookupPrivilegeNameW(
            nullptr,
            &item.Luid,
            name,
            &nameLength))
        {
            wcscpy_s(name, L"Unknown");
        }

        wprintf(
            L"%-40s LUID=%08lX:%08lX  Attributes=0x%08lX",
            name,
            item.Luid.HighPart,
            item.Luid.LowPart,
            item.Attributes
        );

        if (item.Attributes & SE_PRIVILEGE_ENABLED)
            wprintf(L" [Enabled]");

        if (item.Attributes & SE_PRIVILEGE_ENABLED_BY_DEFAULT)
            wprintf(L" [EnabledByDefault]");

        if (item.Attributes & SE_PRIVILEGE_REMOVED)
            wprintf(L" [Removed]");

        if (item.Attributes & SE_PRIVILEGE_USED_FOR_ACCESS)
            wprintf(L" [Used]");

        wprintf(L"\n");
    }
}

bool ShowPrivilegesAndMIC()
{
    HANDLE hToken = nullptr;

    if (!OpenProcessToken(
        GetCurrentProcess(),
        TOKEN_QUERY,
        &hToken))
    {
        wprintf(L"OpenProcessToken: %lu\n", GetLastError());
        return false;
    }

    do{

        DWORD size = 0;
        GetTokenInformation(hToken, TokenIntegrityLevel, nullptr, 0, &size);

        PTOKEN_MANDATORY_LABEL pTIL =
            (PTOKEN_MANDATORY_LABEL)LocalAlloc(LPTR, size);

        if (!pTIL ||
            !GetTokenInformation(hToken, TokenIntegrityLevel, pTIL, size, &size))
        {
            Error(L"GetTokenInformation-TokenIntegrityLevel");
            if (pTIL) LocalFree(pTIL);
            
            break;
        }

        DWORD rid = *GetSidSubAuthority(
            pTIL->Label.Sid,
            *GetSidSubAuthorityCount(pTIL->Label.Sid) - 1
        );
        wprintf(L"当前进程MIC『0x%lx』\n\n", rid);
        LocalFree(pTIL);
    } while (false);

    ShowPrivileges(hToken);

    CloseHandle(hToken);
    return true;
}

std::wstring GetClipboardText()
{
    std::wstring text;

    if (!OpenClipboard(nullptr)) {
        wprintf(L"错误剪贴板打开失败\n");
        return text;
    }

    HANDLE hData = GetClipboardData(CF_UNICODETEXT);

    if (hData)
    {
        LPCWSTR pText = static_cast<LPCWSTR>(GlobalLock(hData));

        if (pText)
        {
            text = pText;
            GlobalUnlock(hData);
        }
    }
    else {
        wprintf(L"❌剪贴板没有CF_UNICODETEXT\n");
    }

    CloseClipboard();

    return text;
}
int writeClip()
{
    const wchar_t* text = L"跨 Job 剪贴板测试：直接存储的数据";

    SIZE_T size = (wcslen(text) + 1) * sizeof(wchar_t);

    // 分配可移动全局内存
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, size);

    if (!hMem)
    {
        wprintf(L"GlobalAlloc: %lu\n", GetLastError());
        return 1;
    }

    // 锁定并写入文本
    void* pMem = GlobalLock(hMem);

    if (!pMem)
    {
        wprintf(L"GlobalLock: %lu\n", GetLastError());
        GlobalFree(hMem);
        return 1;
    }

    memcpy(pMem, text, size);
    GlobalUnlock(hMem);

    // 打开剪贴板
    if (!OpenClipboard(nullptr))
    {
        wprintf(L"OpenClipboard: %lu\n", GetLastError());
        GlobalFree(hMem);
        return 1;
    }

    // 清空旧内容
    if (!EmptyClipboard())
    {
        wprintf(L"EmptyClipboard: %lu\n", GetLastError());
        CloseClipboard();
        GlobalFree(hMem);
        return 1;
    }

    // 直接提交完整数据，不使用延迟渲染
    if (!SetClipboardData(CF_UNICODETEXT, hMem))
    {
        wprintf(L"SetClipboardData: %lu\n", GetLastError());
        CloseClipboard();
        GlobalFree(hMem);
        return 1;
    }

    // 成功后 hMem 的所有权已经转交给系统
    hMem = nullptr;

    CloseClipboard();

    wprintf(L"剪贴板写入成功\n");

    return 0;
}
#include <Windows.h>
#include <cstdio>

void queryJobClipboardRestrictions(HANDLE hJob)
{
    JOBOBJECT_BASIC_UI_RESTRICTIONS ui{};

    if (!QueryInformationJobObject(
        hJob,
        JobObjectBasicUIRestrictions,
        &ui,
        sizeof(ui),
        nullptr))
    {
        wprintf(
            L"QueryInformationJobObject failed: %lu\n",
            GetLastError()
        );
        return;
    }

    DWORD flags = ui.UIRestrictionsClass;

    wprintf(L"UIRestrictionsClass: 0x%08X\n", flags);

    wprintf(
        L"READCLIPBOARD: %s\n",
        flags & JOB_OBJECT_UILIMIT_READCLIPBOARD
        ? L"ENABLED"
        : L"DISABLED"
    );

    wprintf(
        L"WRITECLIPBOARD: %s\n",
        flags & JOB_OBJECT_UILIMIT_WRITECLIPBOARD
        ? L"ENABLED"
        : L"DISABLED"
    );

    wprintf(
        L"HANDLES: %s\n",
        flags & JOB_OBJECT_UILIMIT_HANDLES
        ? L"ENABLED"
        : L"DISABLED"
    );
}
int wmain(int argc, wchar_t* argv[])
{
    _setmode(_fileno(stdout), _O_U16TEXT);//windows内部所有接口都是使用的宽字符(Unicode),控制台是个例外,它默认不使用宽字符,需手动切换
    HANDLE hToken = nullptr;
    
    bool isIsolate = true;


    std::wstring commandLine =
        //LR"(C:\Users\v\source\repos\test\x64\Release\test.exe)"
        //LR"("C:\Windows\System32\notepad.exe")"
        //LR"("D:\b\Chrome\chrome.exe"  --user-data-dir="D:\data")"
        LR"(C:\Windows\System32\cmd.exe)"
    ;
    // 
    //LR"(C:\exe\b\BCompare-zh-5.0.4.30422\BCompare.exe)";

    if (!OpenProcessToken(
        GetCurrentProcess(),
        TOKEN_ADJUST_DEFAULT | TOKEN_QUERY,
        &hToken))
    {
        wprintf(L"OpenProcessToken失败: %lu\n", GetLastError());
        return -1;
    }

    if (
            !setWeakMic(
                hToken,
                0x0
                //0xfff
            )
        ) {

        wprintf(L"SetLowIntegrity失败: %lu\n", GetLastError());
        CloseHandle(hToken);
        exceptionBreak();
        return -1;

    }


    {
        TOKEN_MANDATORY_POLICY policy = {};
        DWORD returned = 0;

        if (GetTokenInformation(
            hToken,
            TokenMandatoryPolicy,
            &policy,
            sizeof(policy),
            &returned))
        {
            wprintf(
                L"TokenMandatoryPolicy: 0x%X\n",
                policy.Policy
            );

            if (!(policy.Policy & TOKEN_MANDATORY_POLICY_NEW_PROCESS_MIN))
            {
                wprintf(L"❌危险：NEW_PROCESS_MIN 未启用\n");
                exceptionBreak();
                return -1;
            }
            wprintf(L"✔NEW_PROCESS_MIN已启用\n\n");
        }
    }
    CloseHandle(hToken);
    {
        ShowPrivilegesAndMIC();
        wprintf(L"\n");
    }
    // 当前进程已经降低到 Low MIC
    // 后续 CreateProcessW 创建的子进程继承 Low MIC
    HANDLE hJob=nullptr;
    if(isIsolate){

        hJob = CreateJobObjectW(
            nullptr, 
            L"Global\\MyClipboardJob"
            );
        {

            if (!hJob)
            {
                Error(L"CreateJobObjectW");
                return -1;
            }

            {
                // 3. 设置 Job UI 限制

                JOBOBJECT_BASIC_UI_RESTRICTIONS ui = {};

                //ui.UIRestrictionsClass = JOB_OBJECT_UILIMIT_ALL;
                //ui.UIRestrictionsClass =
                //    //JOB_OBJECT_UILIMIT_HANDLES
                //    /*|*/JOB_OBJECT_UILIMIT_GLOBALATOMS
                //    ;

                //ui.UIRestrictionsClass = 0;
                /*
                    JOB_OBJECT_UILIMIT_HANDLES 『阻止获得当前Job外的顶层窗口内的子窗口』，『无法跨job粘贴』
                        其它所有项都会导致 『无法跨job获得Edit控件的文本』：
                            JOB_OBJECT_UILIMIT_READCLIPBOARD
                            JOB_OBJECT_UILIMIT_WRITECLIPBOARD
                            JOB_OBJECT_UILIMIT_SYSTEMPARAMETERS
                            JOB_OBJECT_UILIMIT_DISPLAYSETTINGS
                            JOB_OBJECT_UILIMIT_GLOBALATOMS
                            JOB_OBJECT_UILIMIT_DESKTOP
                            JOB_OBJECT_UILIMIT_EXITWINDOWS
                            『当前job无法粘贴』：
                                JOB_OBJECT_UILIMIT_READCLIPBOARD
                            『当前job无法复制和粘贴』：
                                JOB_OBJECT_UILIMIT_WRITECLIPBOARD
                            『无法跨job粘贴』
                                JOB_OBJECT_UILIMIT_SYSTEMPARAMETERS
                                JOB_OBJECT_UILIMIT_DISPLAYSETTINGS
                                JOB_OBJECT_UILIMIT_GLOBALATOMS
                                JOB_OBJECT_UILIMIT_DESKTOP
                                JOB_OBJECT_UILIMIT_EXITWINDOWS

                */
                ui.UIRestrictionsClass =
                    //JOB_OBJECT_UILIMIT_HANDLES /*阻止获得当前Job外的顶层窗口内的子窗口，会导致无法跨job粘贴*/ |

                    //JOB_OBJECT_UILIMIT_READCLIPBOARD |
                    //JOB_OBJECT_UILIMIT_WRITECLIPBOARD |

                    //JOB_OBJECT_UILIMIT_SYSTEMPARAMETERS |
                    JOB_OBJECT_UILIMIT_DISPLAYSETTINGS |
                    //JOB_OBJECT_UILIMIT_GLOBALATOMS |
                    //JOB_OBJECT_UILIMIT_DESKTOP |
                    //JOB_OBJECT_UILIMIT_EXITWINDOWS |

                    0
                    ;
                wprintf(L"ui.UIRestrictionsClass=0x%lx\n", ui.UIRestrictionsClass);

                if (
                    !SetInformationJobObject(
                        hJob,
                        JobObjectBasicUIRestrictions,
                        &ui,
                        sizeof(ui))

                    )
                {
                    Error(L"SetInformationJobObject");
                    return -1;
                }
            }

            if (false) {
                /*
                子进程脱离Job之后不再受限制，JobObjectBasicUIRestrictions的JOB_OBJECT_UILIMIT_HANDLES无法再限制其对其他进程的窗口进行获取与修改文本
                */
                JOBOBJECT_EXTENDED_LIMIT_INFORMATION info = {};
                info.BasicLimitInformation.LimitFlags =
                    //JOB_OBJECT_LIMIT_BREAKAWAY_OK/* 允许子进程主动脱离Job */ |
                    JOB_OBJECT_LIMIT_SILENT_BREAKAWAY_OK/* 子进程自动脱离Job */ |
                    0;
                if (
                    !SetInformationJobObject(
                        hJob,
                        JobObjectExtendedLimitInformation,
                        &info,
                        sizeof(info))

                    )
                {
                    Error(L"SetInformationJobObject_JobObjectExtendedLimitInformation");
                    return -1;
                }

            }
        }
        {
            // 将当前进程加入 Job
            if (!AssignProcessToJobObject(hJob, GetCurrentProcess()))
            {
                printf("AssignProcessToJobObject: %lu\n", GetLastError());
                CloseHandle(hJob);
                exceptionBreak();
                return 1;
            }
        }
    }
    {
        queryJobClipboardRestrictions(nullptr);
    }
    if(false){
        do {

            wprintf(L"\n\nhJob=%ld\n", hJob);
            getchar();
            getchar();
            {

                if (OpenClipboard(nullptr))
                {
                    wprintf(L"CF_UNICODETEXT available: %d\n",
                        IsClipboardFormatAvailable(CF_UNICODETEXT));

                    UINT formats[] = {
                        CF_UNICODETEXT,
                        CF_TEXT,
                        CF_LOCALE
                    };

                    for (UINT format : formats)
                    {
                        SetLastError(0);

                        HANDLE h = GetClipboardData(format);

                        wprintf(L"Format=%u, Handle=%p, Error=%lu\n",
                            format, h, GetLastError());
                    }
                    CloseClipboard();
                }
                wprintf(L"剪贴板文本：%s", GetClipboardText().c_str());
                break;
            }

            std::wstring text;

            if (!OpenClipboard(nullptr)) {
                wprintf(L"错误剪贴板打开失败\n");
                break;

            }
            wprintf(L"CF_UNICODETEXT available: %d\n",
                IsClipboardFormatAvailable(CF_UNICODETEXT));

            HANDLE hData = GetClipboardData(CF_UNICODETEXT);

            if (hData)
            {
                LPCWSTR pText = static_cast<LPCWSTR>(GlobalLock(hData));

                if (pText)
                {
                    text = pText;
                    GlobalUnlock(hData);
                }
                wprintf(L"剪贴板文本：%s\n", text.c_str());
            }
            else {
                wprintf(L"❌剪贴板没有CF_UNICODETEXT\n");
            }

            CloseClipboard();

        } while (false);
        {
            getchar();
            return 0;
        }
    }
    {

        STARTUPINFOW si{};
        si.cb = sizeof(si);

        PROCESS_INFORMATION pi{};


        

        DWORD dwCreationFlags;
        if (isIsolate) {
            dwCreationFlags = CREATE_SUSPENDED;/*挂起进程，之后判断属于Job才放行*/
        }
        else {
            dwCreationFlags = 0;
        }
        BOOL result = CreateProcessW(
            nullptr,                // lpApplicationName
            commandLine.data(),          // lpCommandLine
            nullptr,                // 进程安全属性
            nullptr,                // 线程安全属性
            FALSE,                  // 不继承句柄

            dwCreationFlags
            /*CREATE_NO_WINDOW或CREATE_NEW_CONSOLE 都会导致没有输出*/

            ,
            nullptr,                // 环境变量：使用当前环境
            nullptr,                // 工作目录：继承当前目录
            &si,
            &pi
        );

        if (!result) {
            wprintf(L"创建进程失败\n");
            exceptionBreak();
            return -1;
        }


        wprintf(L"Created PID: %lu\n", pi.dwProcessId);
        if(isIsolate){
            {
                // 6. 验证是否属于 Job

                BOOL inJob = FALSE;

                if (
                    !IsProcessInJob(
                        pi.hProcess,
                        hJob,
                        &inJob
                    )

                    )
                {
                    Error(L"IsProcessInJob");
                    TerminateProcess(pi.hProcess, 1);
                    exceptionBreak();
                    return -1;
                }

                if (!inJob) {
                    wprintf(L"进程加入Job失败，终止进程%lu\n", pi.dwProcessId);
                    TerminateProcess(pi.hProcess, 1);
                    exceptionBreak();
                    return -1;
                }

                std::wcout
                    << L"IsProcessInJob: "
                    << inJob
                    << std::endl;
            }
            {
                // 7. 恢复进程运行

                if (ResumeThread(pi.hThread) == (DWORD)-1)
                {
                    Error(L"ResumeThread");
                    TerminateProcess(pi.hProcess, 1);
                    exceptionBreak();
                    return -1;
                }
                wprintf(L"Process resumed，hJob=%ld", hJob);
            }
        }
        {
            JOBOBJECT_BASIC_UI_RESTRICTIONS ui = {};

            if (QueryInformationJobObject(
                hJob,
                JobObjectBasicUIRestrictions,
                &ui,
                sizeof(ui),
                nullptr))
            {
                wprintf(L"UIRestrictionsClass = 0x%08X\n",
                    ui.UIRestrictionsClass);
            }
            else
            {
                wprintf(L"QueryInformationJobObject: %lu\n",
                    GetLastError());
            }
        }

        wprintf(L"\n\n");

        if(true){
            // 等待子程序执行结束
            WaitForSingleObject(
                pi.hProcess,
                INFINITE
            );

            DWORD exitCode = 0;

            GetExitCodeProcess(
                pi.hProcess,
                &exitCode
            );

            wprintf(L"ExitCode: %lu\n", exitCode);
        }
        else {
            getchar();
        }

        if (pi.hThread)
            CloseHandle(pi.hThread);

        if (pi.hProcess)
            CloseHandle(pi.hProcess);

        if (hJob)
            CloseHandle(hJob);

    }

}
