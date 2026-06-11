/*
File        : commands.c
Description : This file contains the core functionality of the Mini Shell.
Responsibilities:
    1. Load all external commands from external_cmd.txt.
    2. Extract command name from user input.
    3. Identify whether command is: Built-in command or External command or Invalid command
    4. If external -> Execute external commands. else if internal ->  Execute internal commands.
    5. Handle single and multiple pipe commands.
    6. Implemented fg, bg and jobs commands and also it Manages stopped jobs using linked list.

Built-in Commands: exit, cd, pwd,     echo $, echo $?, echo $SHELL,   jobs, fg, bg
External Commands: Commands available in external_cmd.txt are executed using fork() and execvp().
Pipe Handling    : Supports: ls | wc       ls | grep txt | wc      ls | grep txt | sort | wc
Job Control:
    jobs : Displays all stopped processes.
    fg   : Resumes latest stopped process in foreground and waits for completion.
    bg   : Resumes latest stopped process in background without waiting.
Linked List: Used to store stopped processes. New stopped processes are inserted at the beginning of the list so that fg and bg always access the latest job.

Execution Flow:
    User Input -> get_command() -> check_command_type()
    ->  Built-in ------> execute_internal_commands()
    ->  External ------> execute_external_commands()
    ->  Invalid Command
*/

#include "shell.h"

/*builtin commands*/
char *builtins[] = {"echo", "printf", "read", "cd", "pwd", "pushd", "popd", "dirs", "let", "eval",
                    "set", "unset", "export", "declare", "typeset", "readonly", "getopts", "source",
                    "exit", "exec", "shopt", "caller", "true", "type", "hash", "bind", "help", "fg", "bg", "jobs", NULL};


extern int status;
extern char *external_commands[200];

extern list *head;
extern int pid;
extern char current_cmd[100];

void extract_external_commands(char **external_commands)
{
    FILE *fp = fopen("external_cmd.txt","r");
    if(fp==NULL){
        printf("File opened failed\n");
        return;
    }

    char buffer[20];
    int i=0;
    while(fgets(buffer,sizeof(buffer),fp))     //Reads one line from file into buffer, (dest, max char, fp), Reads one line from file into buffer, fgets() returns: valid address on success, so while is keep running till EOF
    {
        buffer[strcspn(buffer,"\n")] = '\0';                // Remove newline character added by fgets() - Replace '\n' with string terminator '\0'
        external_commands[i] = malloc(strlen(buffer)+1);    // Allocate exact memory for current command  +1 for null terminator '\0' -> ex: ls = 3 bytes memory
        strcpy(external_commands[i],buffer);               // Copying command from buffer into dynamically allocated row

        i++;     //moving to next row of array to store next command
    }
    //printf("Total commands = %d\n", i);
    external_commands[i] = NULL;

    fclose(fp);

}


char *get_command(char *input_string)   //fetching 1st command or word from input string, like -> ls -l -> just taking ls only here
{
    //bec in next we have to compare with inbuit 2D array (ex: cd path), when i compare it with array alsways it gives no command even though command cd is there
    //word_array => ls,  return word address
    
    char *word_arr = malloc(strlen(input_string)+1);
    int i=0;
    while(input_string[i] != '\0' && input_string[i] != ' '){
        word_arr[i]=input_string[i];
        i++;
    }
    word_arr[i] = '\0';
    return word_arr;                           //retruning the pointer pointing to the char array containg command
}

int check_command_type(char *command)         //to chcek that command is internal or external
{
    for(int i=0; builtins[i]!= NULL; i++){
        if(strcmp(command,builtins[i])==0)     return BUILTIN;
    }

    for(int i=0; external_commands[i]!= NULL; i++){
        if(strcmp(command,external_commands[i])==0)     return EXTERNAL;
    }

    return NO_COMMAND;
}


void execute_internal_commands(char *input_string)
{
    if (strcmp(input_string, "exit") == 0)             exit(0);
    else if (strncmp(input_string, "cd", 2) == 0){
        if(strcmp(input_string,"cd")==0)     chdir(getenv("HOME"));
        else{
            if(chdir(input_string+3)==-1)    perror("cd");
        }
    }
    else if (strcmp(input_string, "pwd") == 0){
        char buff[50];
        getcwd(buff, 50);
        printf("%s\n", buff);
    }
    else if (strcmp(input_string, "echo $$")==0)   printf("%d\n",getpid());
    else if(strcmp(input_string,"echo $?")==0){
        if(WIFEXITED(status))      printf("%d\n",WEXITSTATUS(status));
        else                       printf("0\n");
    }
    else if(strcmp(input_string,"echo $SHELL")==0) printf("%s\n",getenv("SHELL"));

    else if(strcmp(input_string,"jobs")==0)  print_list();
    else if(strcmp(input_string,"fg")==0){
        if(head == NULL)     printf("No stopped process\n");
        else{
            //printf("PID = %d\n", head->pid);

            printf("[1]+ %s \n", head->cmd);
            kill(head->pid, SIGCONT);                            //continue the stopped process
            while(waitpid(head->pid, &status, WUNTRACED) == -1){
                continue;
            }

            if(WIFEXITED(status) || WIFSIGNALED(status)){      //delete only if it is exited
                delete_first();                                //delete that process from list without waiting for it to clear the resources
            }     
        }
    }

    else if(strcmp(input_string,"bg")==0){
        if(head == NULL)     printf("No stopped process\n");
        else{
            if (kill(head->pid, SIGCONT) == -1){        //continue the stopped process
                perror("Kill");
            }
            delete_first();                            //delete that process from list without waiting for it to clear the resources
        }
    }

    return;
}


void execute_external_commands(char *input_string)
{
    //2D array conversion logic - it should be pointer to pointer(char **) , not pointer to array - (*)[30]
    char *argv[50];
    int argc=0, i=0, j=0, pipe_flag=0;
    argv[argc++] = input_string;                        //First argument starts from beginning
    while(input_string[i] != '\0'){
        
        if(input_string[i]=='|')  pipe_flag++;           //checkig whether pipe is present or not while conversion only
        
        if(input_string[i] == ' '){
            input_string[i] = '\0';                     //Replace space with NULL
            while(input_string[i + 1] == ' ')           //Skip multiple spaces
                i++;
            
            if(input_string[i + 1] != '\0')             //Store address of next word
                argv[argc++] = &input_string[i + 1];
        }
        i++;
    }
    argv[argc] = NULL;


    if(pipe_flag){                                               //pipe is there in input command
        //first split using '|',  ex: ls -l | grep txt | wc   ==> cmd[0]="ls -l", cmd[1]="grep txt", cmd[2]="wc"  ==> then create N-1 pipes and fork N childs, then execvp
        char **cmd[20];
        int cmd_count = 0;
        cmd[cmd_count++] = &argv[0];                      //First command starts from argv[0]
        for(i = 0 ; argv[i] != NULL ; i++){
            if(strcmp(argv[i], "|") == 0){
                argv[i] = NULL;                           //making '|' -> NULL
                cmd[cmd_count++] = &argv[i + 1];          //Next command starts after pipe
            }
        }

        int pipefd[cmd_count][2];
        for(i = 0 ; i < cmd_count - 1 ; i++){            //Creating N-1 PIPES
            if(pipe(pipefd[i]) == -1){                  //if pipe creation failed
                perror("pipe");
                exit(1);
            }                                                                                                                                                                                          
        }   

        for(i = 0 ; i < cmd_count ; i++){                 //creating n childs
            pid_t pid = fork();
            if(pid < 0){
                printf("child creation faild\n");
                return;
            }

            if(pid == 0){     

                if(i == 0)                    dup2(pipefd[i][1], STDOUT_FILENO);         //1st command => ls -l
                else if(i == cmd_count - 1)   dup2(pipefd[i - 1][0], STDIN_FILENO);      //last command => wc
                else{                                                                   //Middle command => grep txt
                    dup2(pipefd[i - 1][0], STDIN_FILENO);
                    dup2(pipefd[i][1], STDOUT_FILENO);
                }

                for(j = 0 ; j < cmd_count - 1 ; j++){     //CLOSE ALL PIPE ENDS
                    close(pipefd[j][0]);
                    close(pipefd[j][1]);
                }

                execvp(cmd[i][0], cmd[i]);             //executing commands => cmd[0]={"ls","-l",NULL}, cmd[1], cmd[2]...
                perror("execvp");
                exit(1);
            }
        }
  
        for(i = 0 ; i < cmd_count - 1 ; i++){           //PARENT CLOSES ALL PIPES
            close(pipefd[i][0]);
            close(pipefd[i][1]);
        }

        for(i = 0 ; i < cmd_count ; i++)       wait(NULL);    //PARENT WAITs FOR ALL CHILDREN
    }

    else{                                                //no pipe
        //printf("No pipe command\n");
        execvp(argv[0], argv);
    }

    return;
}



int insert_first()
{
    printf("INSERTING PID=%d CMD=%s\n",pid,current_cmd);
    list *new = malloc(sizeof(list));
    new->pid = pid;
    strcpy(new->cmd,current_cmd);
    new->link = head;
    head = new;

    return 0;
}

int delete_first()
{
    if(head == NULL)     return -1;
    //printf("Deleting PID=%d\n", head->pid);
    list *temp = head;
    head = head->link;
    free(temp);

    return 0;
}

int print_list()
{
    list *temp = head;
    int count = 1;
    while(temp){
        printf("[%d]+ Stopped\t\t%s\n", count, temp->cmd);
        temp = temp->link;
        count++;
    }

    return 0;
}