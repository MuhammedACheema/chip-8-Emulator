#include <iostream>
#include <string>
#include <SDL.h>

const int width = 640;
const int height = 320;
const char* title = "CHIP-8";

int main(int argc, char* argv[]){
    int result = SDL_Init(SDL_INIT_VIDEO);
    if(result < 0){
        std::cout << SDL_GetError() <<'\n';
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(title, 100,100, width,height,SDL_WINDOW_SHOWN);
    if(window == nullptr){
        std::cout << SDL_GetError() <<'\n';
        SDL_Quit();
        return 1;
    }

    bool running = true; 
    SDL_Event event;
    while(running){
        while(SDL_PollEvent(&event)){
            if(event.type == SDL_QUIT){
                running = false;
            }
        }
        SDL_Delay(16);
    }

    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}