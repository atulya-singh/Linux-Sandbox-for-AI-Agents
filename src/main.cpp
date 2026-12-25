#include <iostream>
#include <sys/wait.h>
#include "executor.h"
using namespace std;
int main(int argc, char* argv[]){
    if (argc < 2){
        cerr << "Usage: " << argv[0] << " <command> [args...]" << '\n';
        return 1;
    }
    ExecutionResult result;
    bool ok = executeCommand(&argv[1], result);
    cout << result.output;
    if (!ok) return 1;
    if (result.timedOut){
        cout << "Command timed out" << '\n';
        return 1;
    }
    if (WIFEXITED(result.status)){
        cout << "Command finished" << '\n';
        cout << "Exit Status " << WEXITSTATUS(result.status) << '\n';
    }
    return 0;
}
