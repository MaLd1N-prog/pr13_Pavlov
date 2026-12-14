#include <iostream>
#include <fstream>
#include <iomanip>
#include <windows.h>
#include <conio.h>

using namespace std;

struct Runner
{
    PROCESS_INFORMATION pi;
    DWORD priority;
    double time;
    int cnt;
    bool finished;
    int place;
};

int main()
{
    setlocale(LC_ALL, "RU");

    Runner runners[5] = {};

    DWORD priorities[5] =
    {
        IDLE_PRIORITY_CLASS,
        BELOW_NORMAL_PRIORITY_CLASS,
        NORMAL_PRIORITY_CLASS,
        ABOVE_NORMAL_PRIORITY_CLASS,
        HIGH_PRIORITY_CLASS
    };

    const char* names[5] =
    {
        "IDLE",
        "BELOW_NORMAL",
        "NORMAL",
        "ABOVE_NORMAL",
        "HIGH"
    };

    int n, start, finish;

    cout << "Количество участников (2-5): ";
    cin >> n;

    if (n < 2 || n > 5)
    {
        cout << "Ошибка" << endl;
        return 1;
    }

    cout << "Начало диапазона: ";
    cin >> start;

    cout << "Конец диапазона: ";
    cin >> finish;

    if (start > finish)
    {
        cout << "Неверный диапазон" << endl;
        return 1;
    }

    for (int i = 0; i < n; i++)
    {
        int p;
        cout << "Приоритет участника " << i + 1 << ":" << endl;
        for (int j = 0; j < 5; j++)
            cout << j + 1 << " - " << names[j] << endl;

        cin >> p;

        if (p < 1 || p > 5)
        {
            cout << "Неверный приоритет" << endl;
            return 1;
        }

        runners[i].priority = priorities[p - 1];
        runners[i].finished = false;
        runners[i].place = 0;
    }

    char workerPath[MAX_PATH];
    GetModuleFileNameA(NULL, workerPath, MAX_PATH);

    char* slash = strrchr(workerPath, '\\');
    if (slash == NULL) return 1;

    strcpy_s(slash + 1, MAX_PATH - (slash + 1 - workerPath), "GonkaProcess.exe");

    DWORD_PTR processMask, systemMask;
    if (!GetProcessAffinityMask(GetCurrentProcess(), &processMask, &systemMask))
    {
        cout << "Ошибка процессора" << endl;
        return 1;
    }

    DWORD_PTR cpuMask = processMask & (~processMask + 1);

    char eventName[100];
    sprintf_s(eventName, "RaceEvent");

    HANDLE event = CreateEventA(NULL, TRUE, FALSE, eventName);
    if (event == NULL)
    {
        cout << "Ошибка создания события" << endl;
        return 1;
    }

    int created = 0;

    for (int i = 0; i < n; i++)
    {
        char fileName[50];
        sprintf_s(fileName, "result%d.txt", i + 1);

        char command[1000];
        sprintf_s(command, "\"%s\" %d %d %s %s",
            workerPath, start, finish, eventName, fileName);

        STARTUPINFOA si = {};
        si.cb = sizeof(si);

        PROCESS_INFORMATION pi = {};

        BOOL result = CreateProcessA(
            workerPath,
            command,
            NULL,
            NULL,
            FALSE,
            CREATE_SUSPENDED,
            NULL,
            NULL,
            &si,
            &pi
        );

        if (!result)
        {
            cout << "Ошибка создания процесса" << endl;
            break;
        }

        runners[i].pi = pi;
        created++;

        if (!SetPriorityClass(pi.hProcess, runners[i].priority))
        {
            cout << "Ошибка приоритета" << endl;
            break;
        }

        if (!SetProcessAffinityMask(pi.hProcess, cpuMask))
        {
            cout << "Ошибка назначения процессора" << endl;
            break;
        }
    }

    if (created != n)
    {
        for (int i = 0; i < created; i++)
        {
            TerminateProcess(runners[i].pi.hProcess, 1);
            CloseHandle(runners[i].pi.hThread);
            CloseHandle(runners[i].pi.hProcess);
        }

        CloseHandle(event);
        return 1;
    }

    cout << "Все процессы созданы" << endl;

    for (int i = 0; i < n; i++)
        ResumeThread(runners[i].pi.hThread);

    SetEvent(event);

    int completed = 0;

    cout << "Гонка началась" << endl;
    cout << "Нажмите C для смены приоритета" << endl;

    while (completed < n)
    {
        for (int i = 0; i < n; i++)
        {
            if (!runners[i].finished)
            {
                DWORD status = WaitForSingleObject(
                    runners[i].pi.hProcess, 0);

                if (status == WAIT_OBJECT_0)
                {
                    runners[i].finished = true;
                    runners[i].place = ++completed;

                    char fileName[50];
                    sprintf_s(fileName, "result%d.txt", i + 1);

                    ifstream file(fileName);
                    file >> runners[i].cnt;
                    file >> runners[i].time;
                    file.close();

                    cout << "Участник " << i + 1  << " завершил гонку" << endl<< " Место: " << runners[i].place << endl;
                }
            }
        }

        if (_kbhit())
        {
            char key = _getch();

            if (key == 'c' || key == 'C' || key == 'с' || key == 'С')
            {
                int participant, c;

                cout << "Номер участника: ";
                cin >> participant;

                if (participant >= 1 && participant <= n)
                {
                    int index = participant - 1;

                    if (!runners[index].finished)
                    {
                        cout << "Новый приоритет (1-5): ";

                        for (int j = 0; j < 5; j++)
                            cout << j + 1 << " - " << names[j] << endl;

                        cin >> c;

                        if (c >= 1 && c <= 5)
                        {
                            if (SetPriorityClass(
                                runners[index].pi.hProcess,
                                priorities[c - 1]))
                            {
                                runners[index].priority = priorities[c - 1];
                                cout << "Приоритет изменён" << endl;
                            }
                            else
                                cout << "Ошибка изменения" << endl;
                        }
                    }
                    else
                        cout << "Процесс уже завершён" << endl;
                }
            }
        }

        Sleep(10);
    }

    cout << left << setw(10) << "Место"
        << setw(12) << "PID"
        << setw(15) << "Приоритет"
        << setw(15) << "Время"
        << setw(15) << "Количество" << endl;

    for (int place = 1; place <= n; place++)
    {
        for (int i = 0; i < n; i++)
        {
            if (runners[i].place == place)
            {
                cout << left << setw(10) << runners[i].place
                    << setw(12) << runners[i].pi.dwProcessId;

                DWORD currentPriority =
                    GetPriorityClass(runners[i].pi.hProcess);

                for (int j = 0; j < 5; j++)
                {
                    if (currentPriority == priorities[j])
                        cout << setw(15) << names[j];
                }

                cout << setw(15) << fixed << setprecision(4)
                    << runners[i].time
                    << setw(15) << runners[i].cnt << endl;
            }
        }
    }

    for (int i = 0; i < n; i++)
    {
        CloseHandle(runners[i].pi.hThread);
        CloseHandle(runners[i].pi.hProcess);
    }

    CloseHandle(event);

    cout << "Гонка - кончилась" << endl;

    return 0;
}