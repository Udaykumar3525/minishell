/* 
    FILE: main.c
    Description: Entry point of the Mini Shell project
    Workflow:
    1. Initializes the default shell prompt as "minishell:~$".
    2. Clears the terminal screen for a clean interface.
    3. Calls scan_input() function.
    4. scan_input() continuously accepts user commands and executes them.

    Functions -> main() : Starts the shell and transfers control to scan_input().
*/


#include <stdio.h>
#include "shell.h"

char prompt_str[50] = "minishell:~$";       //Array to store prompt, u can change prompt using env varibales -> PS1 = new_name

int main()
{
    char inputCMD_str[50];                  //Stores user entered command - like ls, pwd, cd, exit...
    system("clear");                        //to clear the screen to make prompt at starting top position
    scan_input(prompt_str, inputCMD_str);   // Start shell execution
    
    return 0;
}