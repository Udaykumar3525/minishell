/*
    FILE: scan_input.c
    Description: This file handles user interaction, command processing, signal handling and process management.
    Workflow:
        1. Load all external commands from external_cmd.txt into memory.
        2. Register signal handlers: SIGINT  (Ctrl+C), SIGTSTP (Ctrl+Z), SIGCHLD (Child status changes)
        3. Display shell prompt continuously.
        4. Read user input.
        5. Check whether input is:
        a) Prompt change command (PS1=...)
        b) Built-in command
        c) External command
        6. Built-in commands: cd, pwd, exit, echo $$, echo $?, echo $SHELL,  jobs, fg, bg
        7. External commands:
        - Create child process using fork() and Parent waits using waitpid().
        - Child executes command using execvp().
        8. Signal Handling:
        Ctrl+C : If no child is running, print prompt again. If child is running, child gets terminated.
        Ctrl+Z : Stops the foreground process.  Stores stopped process details in linked list.
        SIGCHLD : Clears child resources to avoid zombie processes.
        9. Job Control:
        jobs : Displays all stopped processes.
        fg : Resumes latest stopped process in foreground.
        bg : Resumes latest stopped process in background.
    Data Structures:
    Linked List: Used to store stopped processes because number of stopped processes is dynamic and unknown.
*/


#include "shell.h"

char *external_commands[200];        // Stores all external commands loaded from file, size can be more than 152, so we are using 200, but it can be more also, so we can also use dynamic memory allocation for this
extern char prompt_str[50];         //accessing from main
int pid;                            //to access in handler
int status;                         //child process status to access in handler for echo $?

list *head = NULL;                   // Head of stopped process list
char current_cmd[100];              // Stores current executing command to access in handler for ctrl+z
 
volatile int handler_flag = 0;      //for ctrl+c handling


void signal_handler(int signum)       //own_handler
{
    //printf("\nSIGNAL RECEIVED = %d\n", signum);

    if(signum == SIGINT){
        if(pid == 0)  handler_flag = 1;
    }

    else if(signum == SIGTSTP){
        if(pid == 0)  handler_flag = 1;
    }

    else if (signum == SIGCHLD){                    //to clear the resources of child process to avoid zombie processes, when child process changes state it will generate sigchild, so we are using that signal to clear the resources of that process
        while(waitpid(-1,&status,WNOHANG) > 0);     //to clear the process resources - for bg command logic
    }
}


void scan_input(char *prompt, char *input_string)
{
    extract_external_commands(external_commands);             //loads external commands - convert extrnal command file to 2D array
    
    // changing the behaviour of signals - ctrl+c and ctrl+z  - for only without process/commands
    struct sigaction sa;
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTSTP, &sa, NULL);
    sigaction(SIGCHLD, &sa, NULL);

    //printf("Initial head = %p\n", head);
    while(1){                                        // Infinite shell loop
        pid = 0;                                    //reseting pid before next command to avoid error in handler
        if(handler_flag){
            printf("\n");
            handler_flag=0;
        }

        printf(BLUE "%s" RESET, prompt);                         //Display shell prompt
        
        if(fgets(input_string,50,stdin)==NULL){                //fgets() may return NULL when it gets interrupted by signals like Ctrl+C (SIGINT) or Ctrl+Z (SIGTSTP) while waiting for user input.
            clearerr(stdin);                                  //clearerr(stdin) clears the error/interrupted state of stdin, so that future input operations can continue normally.
            continue;                                          //continue is used to restart the shell loop and display the prompt again instead of processing invalid/stale data.
        }
        input_string[strcspn(input_string,"\n")] = '\0';           //Remove newline
        if(input_string[0] == '\0')     continue;                 //if no inputs passed - Ignore
        char *ptr = input_string;
        while(*ptr == ' ')      ptr++;                            //removing the spaces before commands
        
        //if str contain PS1 and name (PS1=hello) like this, so u cant use strcmp(input_str, "PS1="), u have to use strncmp(input_str, "PS1=", 4)
        //if it is PS1 and its not holding any space then -> we have to change the prompt name 
        if (strncmp(input_string, "PS1=", 4)==0)                //Checking prompt change command
        { 
            //validation -> PS1= hello -> no space b/w equal and name,  PS1=hello world - X, after also no space
            if(input_string[4]==' '){                     //space is there
                printf("Invalid prompt change command. No spaces allowed after 'PS1='.\n");
                continue;
            }
            else{                                            //no space 
                strcpy(prompt, ptr+4);                       //copying from character after =, using pointer arithematic, ex: 100+4 -> 104
            }

        }
        else{                                               //it is not a PS1, means it is command
            char *cmd = get_command(ptr);                   //collecting 1st command or word in cmd 
            //printf("cmd = %s\n", cmd);
            int ret = check_command_type(cmd);              //checking collected command is inbuilt or external
            //printf("ret = %d\n", ret);
            if(ret == BUILTIN){
                execute_internal_commands(ptr);             //logic for executing builtin/internal commands - mainly 3 (cd, pwd, exit)
            }
            else if(ret == EXTERNAL){
                //logic for executing external commands
                //external commands - for running these we use exec, if u use directly it will replace our main parent process , for that we are creating child to overwrite
                
                strcpy(current_cmd,ptr);   //copying input string to global variable to use in handler for ctrl+z, bec when user press ctrl+z we have to store that command in list, so we are using global variable to access in handler
                
                pid = fork();                                                  // Creating child process
                if(pid > 0){                                                   //parent

                    waitpid(pid, &status, WUNTRACED);                          // Wait for child completion/stop
                    if(WIFSTOPPED(status)){                                    //checkinh whether it really stopped or not
                        //printf("STOPPED\n");
                        printf("\n[1]+ Stopped\t\t%s\n", current_cmd);
                        insert_first();                                        // Store stopped process details in linked list
                    }
                }
                else if (pid == 0){   //child
                    //in child means - siganls are occuring while process at that u have to make it default
                    signal(SIGINT, SIG_DFL);                       // Restore default Ctrl+C behavior
                    signal(SIGTSTP, SIG_DFL);                      // Restore default Ctrl+Z behavior
                    execute_external_commands(ptr);                // Execute external command
                }  
                else{
                    printf("Fork failed\n");
                    return;
                }
                
            }
            else{
                printf("Command not found: %s\n", cmd);
                free(cmd);
                continue;
            }

            free(cmd);
        }

    }
    

}