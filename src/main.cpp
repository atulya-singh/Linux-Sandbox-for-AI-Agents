#include <unistd.h>
#include <iostream>
#include <sys/wait.h>
#include <cstdio>
#include <cerrno>
#include <string>
using namespace std;
int main(int argc, char* argv[]){
    if (argc < 2){
        cerr << "Usage: " << argv[0] << " <command> [args...]" << '\n';
        return 1;
    }
    int fd[2];
    if(pipe(fd) == -1){
        perror("pipe");
        return 1;
    }
    pid_t pid = fork();
    if (pid < 0){
        cerr << "Fork Failed" << '\n';
        return 1;
    }
    else if (pid == 0){
        /* child process is going to write to pipe*/
        close(fd[0]); 
        if(dup2(fd[1], STDOUT_FILENO) == -1){
            perror("dup2");
            return 1;
        }
        if(dup2(fd[1], STDERR_FILENO) == -1){
            perror("dup2");
            return 1;
        }
        close(fd[1]);
        execvp(argv[1], &argv[1]);
        // this region only runs if exec fails
        perror("execvp failed");
        _exit(1);

    }
    else{
        close(fd[1]);
        string output;
        char buf[256];
        ssize_t n;
        while ((n = read(fd[0], buf, sizeof(buf))) != 0){
            if (n == -1){
                if (errno == EINTR) continue; 
                perror("read");
                break;
            }
            output.append(buf, n);
        }
        cout << output;
        int status;
        waitpid(pid, &status, 0);
        close(fd[0]);
        if (WIFEXITED(status)){
            cout << "Command finished" << '\n';
            cout << "Exit Status " << WEXITSTATUS(status) << '\n';
        }
    }
    return 0;
}