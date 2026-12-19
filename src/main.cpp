#include <unistd.h>
#include <iostream>
#include <sys/wait.h>
#include <cstdio>
using namespace std;
int main(){
    pid_t pid = fork();
    if (pid < 0){
        cerr << "Fork Failed" << '\n';
        return 1;
    }
    else if (pid == 0){
        execlp("ls", "ls", "-l", nullptr);
        // this region only runs if the child process fails
        perror("execlp failed");
        _exit(1);

    }
    else{
        int status;
        waitpid(pid, &status, 0);
        if (WIFEXITED(status)){
            cout << "Command finished" << '\n';
            cout << "Exit Status" << WEXITSTATUS(status) << '\n';
        }
        else{
            cout << "Command Failed" << '\n';
            cout << "Exit Status" << WEXITSTATUS(status) << '\n';
        }
    }
    return 0;
}