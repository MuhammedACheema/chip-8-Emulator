#include <iostream>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>
#include <stdexcept>
#include <algorithm>
#include <cstdlib>
#include <array>
#include <SDL.h>



// Memory: CHIP-8 has direct access to up to 4 kilobytes of RAM
// Display: 64 x 32 pixels (or 128 x 64 for SUPER-CHIP) monochrome, ie. black or white
// A program counter, often called just “PC”, which points at the current instruction in memory
// One 16-bit index register called “I” which is used to point at locations in memory
// A stack for 16-bit addresses, which is used to call subroutines/functions and return from them
// An 8-bit delay timer which is decremented at a rate of 60 Hz (60 times per second) until it reaches 0
// An 8-bit sound timer which functions like the delay timer, but which also gives off a beeping sound as long as it’s not 0
// 16 8-bit (one byte) general-purpose variable registers numbered 0 through F hexadecimal, ie. 0 through 15 in decimal, called V0 through VF
// VF is also used as a flag register; many instructions will set it to either 1 or 0 based on some rule, for example using it as a carry flag

// the space is reserved when you create an instance of it
struct chp{
    // [number] is how many cells of memory that item will hold
    std::uint8_t memory[4096];
    std::uint8_t registers[16];
    std::uint16_t pc;
    std::uint16_t indexRegister;
    std::uint16_t stack[16];
    std::uint8_t stackPointer;
    std::uint8_t delayTimer;
    std::uint8_t soundTimer;
    std::uint8_t display[2048];
    std::array<std::uint8_t,16> keypad = {};
    std::int8_t waitingKey = -1;
};

// emulator has three simple tasks Fetch/decode/execute loop and this runs infinitely.
// Fetch the instruction from memory at the current PC (program counter)
// Decode the instruction to find out what the emulator should do
// Execute the instruction and do what it tells you
struct decoder{
    std::uint8_t type;
    std::uint16_t NNN;
    std::uint8_t  NN;
    std::uint8_t  N;
    std::uint8_t  X;
    std::uint8_t  Y;
    std::uint16_t opcode;
};

// font set taken from tobias guide.
constexpr std::array<std::uint8_t, 80> fontset = {
    0xF0, 0x90, 0x90, 0x90, 0xF0, // 0
    0x20, 0x60, 0x20, 0x20, 0x70, // 1
    0xF0, 0x10, 0xF0, 0x80, 0xF0, // 2
    0xF0, 0x10, 0xF0, 0x10, 0xF0, // 3
    0x90, 0x90, 0xF0, 0x10, 0x10, // 4
    0xF0, 0x80, 0xF0, 0x10, 0xF0, // 5
    0xF0, 0x80, 0xF0, 0x90, 0xF0, // 6
    0xF0, 0x10, 0x20, 0x40, 0x40, // 7
    0xF0, 0x90, 0xF0, 0x90, 0xF0, // 8
    0xF0, 0x90, 0xF0, 0x10, 0xF0, // 9
    0xF0, 0x90, 0xF0, 0x90, 0x90, // A
    0xE0, 0x90, 0xE0, 0x90, 0xE0, // B
    0xF0, 0x80, 0x80, 0x80, 0xF0, // C
    0xE0, 0x90, 0x90, 0x90, 0xE0, // D
    0xF0, 0x80, 0xF0, 0x80, 0xF0, // E
    0xF0, 0x80, 0xF0, 0x80, 0x80  // F
};

std::vector<std::uint8_t> loadRom(const std::string& filepath) {
    // Open in binary mode and jump to the end (ate) to get the file size
    std::ifstream file(filepath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open ROM file: " + filepath);
    }
    // current read position in the file.
    std::streamsize size = file.tellg();
    if(size <= 0){
       throw std::runtime_error("ROM is empty or cant connect " + filepath);
    }

    // initlize the vector buffer with the size of the file.
    std::vector<std::uint8_t> buffer(static_cast<std::size_t>(size));

    // Rewind to the beginning and read all bytes into the vector
    file.seekg(0, std::ios::beg);
    if (!file.read(reinterpret_cast<char*>(buffer.data()), size)) {
        throw std::runtime_error("Error reading ROM data.");
    }

    return buffer;
}

// will only ever return one 16 bit opcode
std::uint16_t fetch(chp &chip){
    unsigned int first = chip.memory[chip.pc] << 8;
    std::uint16_t opcode = (first | chip.memory[chip.pc+1]);
    chip.pc += 2;
    return opcode;
}

// keeps only the bits we care about
decoder decode (std::uint16_t opcode){
    decoder slice{};
    slice.opcode = opcode;
    slice.type = (opcode & 0xF000) >> 12;
    slice.NNN = opcode & 0x0FFF;
    slice.NN  = opcode & 0x00FF;
    slice.N   = opcode & 0x000F;
    slice.X   = (opcode & 0x0F00)>> 8;
    slice.Y   = (opcode & 0x00F0)>> 4;

    return slice;
}

void render(const chp &chip){
    // the y values
    for(unsigned int y = 0; y < 32; y++){
        for(unsigned int x = 0; x < 64; x++){
            int value = (64*y) + x;
            if(chip.display[value] == 1){
                std::cout << "█";
            }
            else{
                std::cout << " ";
            }
        }
       std::cout << "\n";
    }
}

void draw(chp &chip, const decoder &slice){
    int x = chip.registers[slice.X] % 64;
    int y = chip.registers[slice.Y] % 32;
    chip.registers[0xF] = 0;

    for(unsigned int row = 0; row < slice.N; row++){
        std::uint8_t spritebyte = chip.memory[row + chip.indexRegister];
        for(unsigned int col = 0; col < 8; col++){
            std::uint8_t mask = 0x80 >> col;
            if(x + col >= 64 || y + row >= 32){
                continue;
            }
            if((spritebyte & mask) != 0){
                int index = 64 * (y + row) + (x + col);
                if(chip.display[index] == 1){
                    chip.registers[0xF] = 1;
                }
                chip.display[index] = chip.display[index] xor 1;
            }
        }
    }
}

void execute(const decoder &slice,chp &chip){
    switch (slice.type){
        case 0x0:
            if(slice.NN == 0xE0){
                std::fill(std::begin(chip.display), std::end(chip.display), 0);
            }   
            else if(slice.NNN == 0x0EE){
                chip.stackPointer -= 1;
                chip.pc = chip.stack[chip.stackPointer];
            }
            else{
                std::cout << "Opcode is unknown " <<std::hex <<slice.opcode<< '\n';
            }
            break;
        case 0x1: // Pattern is 1NNN
            chip.pc = slice.NNN; 
            break;
        case 0x2:// Pattern is 2NNN
            chip.stack[chip.stackPointer] = chip.pc;
            chip.stackPointer += 1;
            chip.pc = slice.NNN;
            break;
        case 0x3: // Pattern is 3XNN
            if(chip.registers[slice.X] == slice.NN){
                chip.pc += 2; 
            }
            break;
        case 0x4: // Pattern is 4XNN
            if(chip.registers[slice.X] != slice.NN){
                chip.pc += 2; 
            }
            break;
        case 0x5: // Pattern is 5XY0
            if(chip.registers[slice.X] == chip.registers[slice.Y]){
                chip.pc += 2; 
            }
            break;
        case 0x6: // Pattern is 6XNN
            chip.registers[slice.X] = slice.NN; 
            break;
        case 0x7:
            chip.registers[slice.X] += slice.NN;
            break;
        case 0x8:// Pattern is 8XYN
            if(slice.N == 0X0){ 
                chip.registers[slice.X] = chip.registers[slice.Y];
            }
            else if(slice.N == 0X1){
                chip.registers[slice.X] = chip.registers[slice.X] | chip.registers[slice.Y];
            }
            else if(slice.N == 0X2){
                chip.registers[slice.X] = chip.registers[slice.X] & chip.registers[slice.Y];
            }
            else if(slice.N == 0X3){
                chip.registers[slice.X] = chip.registers[slice.X] ^ chip.registers[slice.Y];
            }
            else if(slice.N == 0X4){
                int local = chip.registers[slice.X] + chip.registers[slice.Y];
                if (local > 255){
                    chip.registers[slice.X] = local - 256;
                    chip.registers[0xF] = 1;
                } else{
                    chip.registers[slice.X] = local;
                    chip.registers[0xF] = 0;
                }
            }
            else if(slice.N == 0X5){
                int local = chip.registers[slice.X] - chip.registers[slice.Y];
                if (chip.registers[slice.X] >= chip.registers[slice.Y]){
                    chip.registers[slice.X] = local;
                    chip.registers[0xF] = 1;
                } else{
                    chip.registers[slice.X] = local;
                    chip.registers[0xF] = 0;
                }
            }
            else if(slice.N == 0X6){
                int local = chip.registers[slice.X] & 1;
                chip.registers[slice.X] = chip.registers[slice.X] >> 1;
                chip.registers[0xF] = local;
            }
            else if(slice.N == 0X7){
                int local = chip.registers[slice.Y] - chip.registers[slice.X];
                if (chip.registers[slice.X] <= chip.registers[slice.Y]){
                    chip.registers[slice.X] = local;
                    chip.registers[0xF] = 1;
                } else{
                    chip.registers[slice.X] = local;
                    chip.registers[0xF] = 0;
                }
            }
            else if(slice.N == 0XE){
                std::uint8_t local = (chip.registers[slice.X] & 0x80) >> 7;
                chip.registers[slice.X] = chip.registers[slice.X] << 1;
                chip.registers[0xF] = local;
            }
            else{
                std::cout << "Opcode is unknown " <<std::hex <<slice.opcode<< '\n';
            }
            break;
        case 0x9: // Pattern is 9XY0
            if(chip.registers[slice.X] != chip.registers[slice.Y]){
                chip.pc += 2; 
            }
            break;
        case 0xA:// Pattern is ANNN
            chip.indexRegister = slice.NNN;
            break;
        case 0xB:// Pattern is BNNN
            chip.pc = slice.NNN + chip.registers[0x0];
            break;
        case 0xC:// Pattern is CXNN
            chip.registers[slice.X] = slice.NN & (std::rand() % 256);
            break;
        case 0xD: // Pattern is DXYN
            draw(chip, slice);
            break;
        case 0xE: // Pattern is EXNN
            if(slice.NN == 0x9E){
                if(chip.keypad[chip.registers[slice.X] & 0xF] == 1){
                    chip.pc += 2;
                }
            }
            else if(slice.NN == 0xA1){
                if(chip.keypad[chip.registers[slice.X] & 0xF] == 0){
                    chip.pc += 2;
                }
            }
            else{
                std::cout << "Opcode is unknown " << std::hex << slice.opcode <<  '\n';
            }
            break;
        case 0xF:
            if(slice.NN == 0x1E){
                chip.indexRegister += chip.registers[slice.X];
            }
            else if(slice.NN == 0X07){
                chip.registers[slice.X] = chip.delayTimer;
            }
            else if(slice.NN == 0X15){
                chip.delayTimer = chip.registers[slice.X];
            }
            else if(slice.NN == 0X18){
                chip.soundTimer = chip.registers[slice.X];
            }
            else if(slice.NN == 0X29){
                chip.indexRegister = 0x050 + (5 * (chip.registers[slice.X] & 0xF));
            }
            else if(slice.NN == 0x33){
                chip.memory[chip.indexRegister] = chip.registers[slice.X] / 100;
                chip.memory[chip.indexRegister + 1] = (chip.registers[slice.X] % 100)/10;
                chip.memory[chip.indexRegister + 2] = chip.registers[slice.X] % 10;
            }
            else if(slice.NN == 0x55){ //"modern quirk: I unchanged"
                unsigned int size = slice.X;
                for(unsigned int i = 0; i <= size; i++){
                    chip.memory[chip.indexRegister + i] = chip.registers[i];
                }
            }
            else if(slice.NN == 0x65){ //"modern quirk: I unchanged"
                unsigned int size = slice.X;
                for(unsigned int i = 0; i <= size; i++){
                    chip.registers[i] = chip.memory[chip.indexRegister + i];
                }
            }
            else if(slice.NN == 0X0A){
                if(chip.waitingKey == -1){
                    for(unsigned int i = 0; i < chip.keypad.size(); i++){
                        if(chip.keypad[i] == 1){
                            chip.waitingKey = i;
                            break;
                        }
                    }
                    chip.pc -= 2;
                }
                else if(chip.keypad[chip.waitingKey] == 0){
                    chip.registers[slice.X] = chip.waitingKey;
                    chip.waitingKey = -1;
                }
                else{
                    chip.pc -= 2;
                }
            }
            else{
                std::cout << "Opcode is unknown " << std::hex << slice.opcode <<  '\n';
            }
            break;
        
        default:
            std::cout << "Opcode is unknown and not found "  <<std::hex <<slice.opcode  << "\n";
            break;
    }   
}

void drawScreen(SDL_Renderer *renderer,const chp &chip){
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_SetRenderDrawColor(renderer,255, 255, 255, 255);

    for(unsigned int y = 0; y < 32; y++){
        for(unsigned int x = 0; x < 64; x++){
            int index = (64*y) + x;
            if(chip.display[index] == 1){
                SDL_Rect pixel;
                pixel.x = x * 10; 
                pixel.y = y * 10; 
                pixel.w = 10; 
                pixel.h = 10;
                SDL_RenderFillRect(renderer, &pixel);
            }
        }
    }
    SDL_RenderPresent(renderer);
}

int mapKey(SDL_Keycode key){
    switch(key){
        case SDLK_1:
            return 0x1;
        case SDLK_2:
            return 0x2;
        case SDLK_3:
            return 0x3;
        case SDLK_4:
            return 0xC;
        case SDLK_q:
            return 0x4;
        case SDLK_w:
            return 0x5;
        case SDLK_e:
            return 0x6;
        case SDLK_r:
            return 0xD;
        case SDLK_a:
            return 0x7;
        case SDLK_s:
            return 0x8;
        case SDLK_d:
            return 0x9;
        case SDLK_f:
            return 0xE;
        case SDLK_z:
            return 0xA;
        case SDLK_x:
            return 0x0;
        case SDLK_c:
            return 0xB;
        case SDLK_v:
            return 0xF;
        default:
            return -1;
    }
}

const int width = 640;
const int height = 320;
const char* title = "CHIP-8";


int main(int argc, char* argv[]){
    // {} initilizes them all as 0s
    chp chip{}; 
    chip.pc = 0x200;
    chip.waitingKey = 0;

    std::string filepath = "roms/tetris.rom";
    std::vector<std::uint8_t> roms = loadRom(filepath);

    if(roms.size() > (4096 - 0x200)){
        throw std::runtime_error("ROM is too large for CHIP-8 memory " + filepath);
    }
    for(unsigned int i = 0; i < roms.size(); i++){
        chip.memory[0x200 + i] = roms[i];
    }
    for(unsigned int i = 0; i < fontset.size(); i++){
        chip.memory[0x050 + i] = fontset[i];
    }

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
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
     if(renderer == nullptr){
        std::cout << SDL_GetError() <<'\n';
        SDL_DestroyWindow(window);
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
            else if(event.type == SDL_KEYDOWN ){
                    std::int8_t keyCode = mapKey(event.key.keysym.sym);
                    if(keyCode != -1){
                        chip.keypad[keyCode] = 1;
                    }
                }
            else if(event.type == SDL_KEYUP){
                std::int8_t keyCode = mapKey(event.key.keysym.sym);
                if(keyCode != -1){
                    chip.keypad[keyCode] = 0;
                }
            }
        }

        for(unsigned int i = 0; i < 10; i++){
            std::uint16_t opcodes = fetch(chip);
            decoder slice = decode (opcodes);
            execute(slice,chip);
        }
        if(chip.delayTimer > 0){
            chip.delayTimer -= 1;
        }
        if(chip.soundTimer> 0){
            chip.soundTimer -= 1;
        }
        drawScreen(renderer, chip);
        SDL_Delay(16);
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}