#include <unistd.h>
#include <iostream>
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
        // execlp() only returns if an error occurred
        perror("execlp failed");
        _exit(1); // Use _exit() in child so parent's I/O buffers aren't flushed twice

    }
    else{
        wait(nullptr);
        cout << "Command finished" << '\n';
    }
    return 0;
}