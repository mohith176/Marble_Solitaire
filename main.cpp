#include "glad/glad.h"
#include <GLFW/glfw3.h>
#include "imgui.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"

#include <iostream>
#include <vector>
#include <chrono>
#include <stack>
#include <string>
#include <sstream>
#include <iomanip>  // For setfill and setw
#include <cmath>    // For round, cos, and sin

// Constants for game settings
const int BOARD_SIZE = 7;
const float CELL_SIZE = 0.1f;
const float MARBLE_SIZE = 0.04f;
const float BOARD_OFFSET_X = -0.35f;
const float BOARD_OFFSET_Y = -0.35f;
const int MAX_UNDO_STEPS = 20;

// Debug flags
const bool DEBUG_MOUSE = true;

// Shader source code
const char* vertexShaderSource = R"(
    #version 330 core
    layout (location = 0) in vec2 aPos;
    uniform vec2 uOffset;
    uniform vec2 uScale;
    uniform vec3 uColor;
    out vec3 ourColor;
    void main() {
        gl_Position = vec4(aPos * uScale + uOffset, 0.0, 1.0);
        ourColor = uColor;
    }
)";

const char* fragmentShaderSource = R"(
    #version 330 core
    in vec3 ourColor;
    out vec4 FragColor;
    void main() {
        FragColor = vec4(ourColor, 1.0);
    }
)";

// Forward declarations
void framebuffer_size_callback(GLFWwindow* window, int width, int height);
unsigned int compileShader(unsigned int type, const char* source);
unsigned int createShaderProgram(const char* vertexShaderSource, const char* fragmentShaderSource);
void createSquareVertices(float vertices[]);
void createCircleVertices(float vertices[], int segments);

// Game state
enum CellState {
    INVALID = -1,
    EMPTY = 0,
    MARBLE = 1
};

struct Position {
    int row;
    int col;
};

struct Move {
    Position from;
    Position to;
    Position jumped;
};

struct GameState {
    CellState board[BOARD_SIZE][BOARD_SIZE];
    int remainingMarbles;
    std::chrono::steady_clock::time_point startTime;
    int elapsedSeconds;
    bool gameStarted;
    bool gameOver;
    bool playerWon;
    Position selectedPos;
    bool hasSelection;
    std::stack<Move> moveHistory;
    std::stack<Move> redoStack;
    
    // Notification fields
    bool showNotification;
    float notificationTime;
    std::string notificationMessage;
    ImVec4 notificationColor;
};

// Print board state for debugging
void printBoardState(const GameState& gameState) {
    std::cout << "Board State:" << std::endl;
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            if (gameState.board[row][col] == INVALID) {
                std::cout << "X ";
            } else if (gameState.board[row][col] == EMPTY) {
                std::cout << "_ ";
            } else if (gameState.board[row][col] == MARBLE) {
                std::cout << "O ";
            }
        }
        std::cout << std::endl;
    }
    std::cout << std::endl;
}

// Show notification
void showNotification(GameState& gameState, const std::string& message, const ImVec4& color, float duration = 2.0f) {
    gameState.showNotification = true;
    gameState.notificationMessage = message;
    gameState.notificationColor = color;
    gameState.notificationTime = duration;
}

// Initialize game board
void initializeBoard(GameState& gameState) {
    // Reset state
    gameState.remainingMarbles = 0;
    gameState.startTime = std::chrono::steady_clock::now();
    gameState.elapsedSeconds = 0;
    gameState.gameStarted = true;
    gameState.gameOver = false;
    gameState.playerWon = false;
    gameState.hasSelection = false;
    
    // Reset notification
    gameState.showNotification = false;
    gameState.notificationTime = 0.0f;
    gameState.notificationMessage = "";
    
    // Clear stacks
    while(!gameState.moveHistory.empty()) gameState.moveHistory.pop();
    while(!gameState.redoStack.empty()) gameState.redoStack.pop();
    
    // Set up English-style board layout
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            // Top and bottom rows: positions 0,1,2 and 4,5,6 are invalid
            if ((row < 2 && (col < 2 || col > 4)) || 
                (row > 4 && (col < 2 || col > 4))) {
                gameState.board[row][col] = INVALID;
            }
            // Center hole
            else if (row == 3 && col == 3) {
                gameState.board[row][col] = EMPTY;
            }
            // Valid spots with marbles
            else {
                gameState.board[row][col] = MARBLE;
                gameState.remainingMarbles++;
            }
        }
    }

    if (DEBUG_MOUSE) {
        std::cout << "Board initialized:" << std::endl;
        printBoardState(gameState);
    }
    
    // Show welcome notification
    showNotification(gameState, "Game started! Select a marble to begin.", ImVec4(0.2f, 0.6f, 0.8f, 1.0f), 3.0f);
}

// Check if a move is valid with detailed debugging
bool isValidMove(GameState& gameState, Position from, Position to) {
    // Debug info
    if (DEBUG_MOUSE) {
        std::cout << "Checking move from (" << from.row << "," << from.col << ") to (" 
                  << to.row << "," << to.col << ")" << std::endl;
    }
    
    // Check if positions are valid
    if (from.row < 0 || from.row >= BOARD_SIZE || from.col < 0 || from.col >= BOARD_SIZE ||
        to.row < 0 || to.row >= BOARD_SIZE || to.col < 0 || to.col >= BOARD_SIZE) {
        if (DEBUG_MOUSE) std::cout << "Invalid: Position out of bounds" << std::endl;
        return false;
    }
    
    // Check if "from" has a marble and "to" is empty
    if (gameState.board[from.row][from.col] != MARBLE) {
        if (DEBUG_MOUSE) std::cout << "Invalid: Origin doesn't have a marble" << std::endl;
        return false;
    }
    
    if (gameState.board[to.row][to.col] != EMPTY) {
        if (DEBUG_MOUSE) std::cout << "Invalid: Destination is not empty" << std::endl;
        return false;
    }
    
    // Check if move is horizontal or vertical by 2 spaces
    int rowDiff = to.row - from.row;
    int colDiff = to.col - from.col;
    
    if (DEBUG_MOUSE) {
        std::cout << "Move delta: rowDiff=" << rowDiff << ", colDiff=" << colDiff << std::endl;
    }
    
    if ((rowDiff == 0 && abs(colDiff) == 2) || (colDiff == 0 && abs(rowDiff) == 2)) {
        // Check if there's a marble to jump over
        int middleRow = from.row + rowDiff / 2;
        int middleCol = from.col + colDiff / 2;
        
        if (DEBUG_MOUSE) {
            std::cout << "Middle position: (" << middleRow << "," << middleCol << ") has " 
                      << (gameState.board[middleRow][middleCol] == MARBLE ? "a marble" : "no marble") << std::endl;
        }
        
        return gameState.board[middleRow][middleCol] == MARBLE;
    }
    
    if (DEBUG_MOUSE) std::cout << "Invalid: Not a move of distance 2 in a straight line" << std::endl;
    return false;
}

// Execute a move
void makeMove(GameState& gameState, Position from, Position to) {
    int middleRow = from.row + (to.row - from.row) / 2;
    int middleCol = from.col + (to.col - from.col) / 2;
    
    if (DEBUG_MOUSE) {
        std::cout << "Making move from (" << from.row << "," << from.col << ") to (" 
                  << to.row << "," << to.col << ")" << std::endl;
        std::cout << "Removing marble at (" << middleRow << "," << middleCol << ")" << std::endl;
    }
    
    // Record move for undo/redo
    Move move;
    move.from = from;
    move.to = to;
    move.jumped = {middleRow, middleCol};
    
    // Clear redo stack when making a new move
    while (!gameState.redoStack.empty()) {
        gameState.redoStack.pop();
    }
    
    // Apply move
    gameState.board[from.row][from.col] = EMPTY;
    gameState.board[middleRow][middleCol] = EMPTY;
    gameState.board[to.row][to.col] = MARBLE;
    gameState.remainingMarbles--;
    
    // Store the move
    gameState.moveHistory.push(move);
    
    // Limit undo stack size
    if (gameState.moveHistory.size() > MAX_UNDO_STEPS) {
        std::stack<Move> tempStack;
        while (gameState.moveHistory.size() > 1) {
            tempStack.push(gameState.moveHistory.top());
            gameState.moveHistory.pop();
        }
        gameState.moveHistory.pop(); // Remove oldest move
        while (!tempStack.empty()) {
            gameState.moveHistory.push(tempStack.top());
            tempStack.pop();
        }
    }
    
    if (DEBUG_MOUSE) {
        std::cout << "Board after move:" << std::endl;
        printBoardState(gameState);
    }
    
    // Show notification for remaining marbles
    if (gameState.remainingMarbles <= 5) {
        std::stringstream ss;
        ss << "Only " << gameState.remainingMarbles << " marbles remaining!";
        showNotification(gameState, ss.str(), ImVec4(0.2f, 0.6f, 0.8f, 1.0f), 1.5f);
    }
}

// Undo last move
void undoMove(GameState& gameState) {
    if (gameState.moveHistory.empty()) return;
    
    Move lastMove = gameState.moveHistory.top();
    gameState.moveHistory.pop();
    
    if (DEBUG_MOUSE) {
        std::cout << "Undoing move from (" << lastMove.from.row << "," << lastMove.from.col 
                  << ") to (" << lastMove.to.row << "," << lastMove.to.col << ")" << std::endl;
    }
    
    // Restore the board state
    gameState.board[lastMove.from.row][lastMove.from.col] = MARBLE;
    gameState.board[lastMove.jumped.row][lastMove.jumped.col] = MARBLE;
    gameState.board[lastMove.to.row][lastMove.to.col] = EMPTY;
    gameState.remainingMarbles += 1;
    
    // Add to redo stack
    gameState.redoStack.push(lastMove);
    
    if (DEBUG_MOUSE) {
        std::cout << "Board after undo:" << std::endl;
        printBoardState(gameState);
    }
    
    // Show notification
    showNotification(gameState, "Move undone", ImVec4(0.2f, 0.6f, 0.8f, 1.0f), 1.0f);
}

// Redo move
void redoMove(GameState& gameState) {
    if (gameState.redoStack.empty()) return;
    
    Move redoMove = gameState.redoStack.top();
    gameState.redoStack.pop();
    
    if (DEBUG_MOUSE) {
        std::cout << "Redoing move from (" << redoMove.from.row << "," << redoMove.from.col 
                  << ") to (" << redoMove.to.row << "," << redoMove.to.col << ")" << std::endl;
    }
    
    // Apply the move again
    gameState.board[redoMove.from.row][redoMove.from.col] = EMPTY;
    gameState.board[redoMove.jumped.row][redoMove.jumped.col] = EMPTY;
    gameState.board[redoMove.to.row][redoMove.to.col] = MARBLE;
    gameState.remainingMarbles -= 1;
    
    // Add to history
    gameState.moveHistory.push(redoMove);
    
    if (DEBUG_MOUSE) {
        std::cout << "Board after redo:" << std::endl;
        printBoardState(gameState);
    }
    
    // Show notification
    showNotification(gameState, "Move redone", ImVec4(0.2f, 0.6f, 0.8f, 1.0f), 1.0f);
}

// Check if any valid moves remain
bool hasValidMoves(GameState& gameState) {
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            if (gameState.board[row][col] == MARBLE) {
                // Check all four directions
                Position dirs[4] = {{-2, 0}, {2, 0}, {0, -2}, {0, 2}};
                
                for (int i = 0; i < 4; i++) {
                    Position to = {row + dirs[i].row, col + dirs[i].col};
                    if (to.row >= 0 && to.row < BOARD_SIZE && to.col >= 0 && to.col < BOARD_SIZE) {
                        if (isValidMove(gameState, {row, col}, to)) {
                            return true;
                        }
                    }
                }
            }
        }
    }
    return false;
}

// Check if game is over
void checkGameState(GameState& gameState) {
    if (!gameState.gameStarted || gameState.gameOver) return;
    
    if (!hasValidMoves(gameState)) {
        gameState.gameOver = true;
        gameState.playerWon = (gameState.remainingMarbles == 1);
        
        // Show game over notification
        if (gameState.playerWon) {
            showNotification(gameState, "YOU WON! Congratulations!", ImVec4(0.2f, 0.8f, 0.2f, 1.0f), 6.0f);
        } else {
            std::stringstream ss;
            ss << "Game Over! " << gameState.remainingMarbles << " marbles remaining.";
            showNotification(gameState, ss.str(), ImVec4(0.8f, 0.2f, 0.2f, 1.0f), 6.0f);
        }
        
        if (DEBUG_MOUSE) {
            std::cout << "Game over! Player " << (gameState.playerWon ? "won" : "lost") << std::endl;
            std::cout << "Marbles remaining: " << gameState.remainingMarbles << std::endl;
        }
    }
}

// Handle a mouse click at the given coordinates
void handleMouseClick(GameState& gameState, double xpos, double ypos, int display_w, int display_h) {
    // Convert screen coordinates to normalized device coordinates
    float ndcX = (2.0f * xpos / display_w) - 1.0f;
    float ndcY = 1.0f - (2.0f * ypos / display_h);
    
    // Debug precise board coordinates
    float boardX = (ndcX - BOARD_OFFSET_X) / (CELL_SIZE * 1.2f);
    float boardY = (ndcY - BOARD_OFFSET_Y) / (CELL_SIZE * 1.2f);
    
    // Convert to game board coordinates
    int col = round(boardX);
    int row = round(boardY);
    
    if (DEBUG_MOUSE) {
        std::cout << "Mouse clicked at screen: (" << xpos << ", " << ypos << ")" << std::endl;
        std::cout << "NDC: (" << ndcX << ", " << ndcY << ")" << std::endl;
        std::cout << "Precise board position: (" << boardY << ", " << boardX << ")" << std::endl;
        std::cout << "Rounded to: row=" << row << ", col=" << col << std::endl;
        std::cout << "Current board state:" << std::endl;
        printBoardState(gameState);
    }
    
    // Check if click is inside the game board
    if (row >= 0 && row < BOARD_SIZE && col >= 0 && col < BOARD_SIZE) {
        if (gameState.board[row][col] != INVALID) {
            if (!gameState.hasSelection) {
                // Select a marble
                if (gameState.board[row][col] == MARBLE) {
                    gameState.selectedPos = {row, col};
                    gameState.hasSelection = true;
                    if (DEBUG_MOUSE) std::cout << "Selected marble at row=" << row << ", col=" << col << std::endl;
                } else {
                    if (DEBUG_MOUSE) std::cout << "Clicked on empty cell, no selection made" << std::endl;
                    showNotification(gameState, "Select a marble first!", ImVec4(0.9f, 0.7f, 0.0f, 1.0f), 1.5f);
                }
            } else {
                // Attempt to move selected marble
                if (row == gameState.selectedPos.row && col == gameState.selectedPos.col) {
                    // Deselect if clicked on the same marble
                    gameState.hasSelection = false;
                    if (DEBUG_MOUSE) std::cout << "Deselected marble" << std::endl;
                } else if (isValidMove(gameState, gameState.selectedPos, {row, col})) {
                    // Make the move
                    if (DEBUG_MOUSE) std::cout << "Valid move from (" << gameState.selectedPos.row << "," 
                                      << gameState.selectedPos.col << ") to (" << row << "," << col << ")" << std::endl;
                    makeMove(gameState, gameState.selectedPos, {row, col});
                    gameState.hasSelection = false;
                    
                    // Check if game is over after the move
                    checkGameState(gameState);
                } else if (gameState.board[row][col] == MARBLE) {
                    // Select a different marble
                    if (DEBUG_MOUSE) std::cout << "Selected different marble at row=" << row << ", col=" << col << std::endl;
                    gameState.selectedPos = {row, col};
                } else {
                    if (DEBUG_MOUSE) std::cout << "Invalid move attempt" << std::endl;
                    // Show invalid move notification
                    showNotification(gameState, "Invalid move! Must jump over a marble to an empty space.", 
                                   ImVec4(0.9f, 0.5f, 0.0f, 1.0f), 1.5f);
                    // Invalid move, maintain selection
                }
            }
        } else {
            if (DEBUG_MOUSE) std::cout << "Clicked on invalid cell" << std::endl;
            showNotification(gameState, "That's not a valid board position!", ImVec4(0.9f, 0.5f, 0.0f, 1.0f), 1.5f);
        }
    } else {
        if (DEBUG_MOUSE) std::cout << "Click outside board bounds" << std::endl;
        showNotification(gameState, "Click within the game board!", ImVec4(0.9f, 0.5f, 0.0f, 1.0f), 1.5f);
    }
}

int main() {
    // Initialize GLFW
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return -1;
    }

    // Set OpenGL version to 3.3
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // Create a windowed mode window and its OpenGL context
    GLFWwindow* window = glfwCreateWindow(800, 600, "Marble Solitaire", NULL, NULL);
    if (!window) {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }

    // Make the window's context current
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    
    // Set sticky keys to better handle input
    glfwSetInputMode(window, GLFW_STICKY_MOUSE_BUTTONS, GLFW_TRUE);

    // Load OpenGL functions using GLAD
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;  // Don't change mouse cursor

    // Setup Platform/Renderer bindings
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    // Setup Dear ImGui style
    ImGui::StyleColorsDark();
    
    // Reduce ImGui window opacity to see game better
    ImGui::GetStyle().Alpha = 0.9f;

    // Create shader program
    unsigned int shaderProgram = createShaderProgram(vertexShaderSource, fragmentShaderSource);
    
    // Generate square vertices
    float squareVertices[8];
    createSquareVertices(squareVertices);
    
    // Generate circle vertices (36 segments for smooth circles)
    const int circleSegments = 36;
    float circleVertices[circleSegments * 2];
    createCircleVertices(circleVertices, circleSegments);
    
    // VAO and VBO for square
    unsigned int squareVAO, squareVBO;
    glGenVertexArrays(1, &squareVAO);
    glGenBuffers(1, &squareVBO);
    
    glBindVertexArray(squareVAO);
    glBindBuffer(GL_ARRAY_BUFFER, squareVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(squareVertices), squareVertices, GL_STATIC_DRAW);
    
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    // VAO and VBO for circle
    unsigned int circleVAO, circleVBO;
    glGenVertexArrays(1, &circleVAO);
    glGenBuffers(1, &circleVBO);
    
    glBindVertexArray(circleVAO);
    glBindBuffer(GL_ARRAY_BUFFER, circleVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(circleVertices), circleVertices, GL_STATIC_DRAW);
    
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    // Initialize game state
    GameState gameState;
    initializeBoard(gameState);
    
    // State
    ImVec4 clear_color = ImVec4(0.1f, 0.1f, 0.2f, 1.00f);
    bool showControls = true;
    bool showInstructions = true;
    
    // Mouse state tracking
    bool mousePressed = false;
    
    // Uniforms location
    int offsetLoc = glGetUniformLocation(shaderProgram, "uOffset");
    int scaleLoc = glGetUniformLocation(shaderProgram, "uScale");
    int colorLoc = glGetUniformLocation(shaderProgram, "uColor");

    std::cout << "Game initialized. Click on marbles to play." << std::endl;
    printBoardState(gameState);

    // Main loop
    while (!glfwWindowShouldClose(window)) {
        // Poll and handle events
        glfwPollEvents();
        
        // Update game time if playing
        if (gameState.gameStarted && !gameState.gameOver) {
            auto currentTime = std::chrono::steady_clock::now();
            gameState.elapsedSeconds = std::chrono::duration_cast<std::chrono::seconds>(
                currentTime - gameState.startTime).count();
        }

        // Get window size
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        
        // Start the Dear ImGui frame first to check for mouse capture
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        
        // Update notification timer
        if (gameState.showNotification) {
            gameState.notificationTime -= io.DeltaTime;
            if (gameState.notificationTime <= 0.0f) {
                gameState.showNotification = false;
            }
        }
        
        // Game control panel
        if (showControls) {
            ImGui::Begin("Game Controls", &showControls);
            
            if (!gameState.gameStarted || gameState.gameOver) {
                if (ImGui::Button("New Game")) {
                    initializeBoard(gameState);
                }
            } else {
                if (ImGui::Button("Restart")) {
                    initializeBoard(gameState);
                }
            }
            
            ImGui::SameLine();
            
            if (ImGui::Button("Undo") && !gameState.moveHistory.empty() && !gameState.gameOver) {
                undoMove(gameState);
            }
            
            ImGui::SameLine();
            
            if (ImGui::Button("Redo") && !gameState.redoStack.empty() && !gameState.gameOver) {
                redoMove(gameState);
            }
            
            ImGui::Text("Remaining marbles: %d", gameState.remainingMarbles);
            ImGui::Text("Time: %02d:%02d", gameState.elapsedSeconds / 60, gameState.elapsedSeconds % 60);
            
            if (gameState.gameOver) {
                ImGui::Separator();
                if (gameState.playerWon) {
                    ImGui::TextColored(ImVec4(0.2f, 0.8f, 0.2f, 1.0f), "You Won! Great job!");
                } else {
                    ImGui::TextColored(ImVec4(0.8f, 0.2f, 0.2f, 1.0f), "Game Over!");
                    ImGui::Text("Marbles remaining: %d", gameState.remainingMarbles);
                }
            }
            
            ImGui::End();
        }
        
        // Show instructions window with fixed flags
        ImGui::Begin("Instructions", &showInstructions, ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::Text("How to play Marble Solitaire:");
        ImGui::BulletText("Click on a marble to select it");
        ImGui::BulletText("Click on an empty position to move the selected marble");
        ImGui::BulletText("Valid moves: Jump over one marble to an empty space");
        ImGui::BulletText("The jumped marble is removed from the board");
        ImGui::BulletText("Goal: Leave only one marble on the board");
        
        // Add debug button to print board state
        if (DEBUG_MOUSE) {
            if (ImGui::Button("Print Board State")) {
                std::cout << "Current board state:" << std::endl;
                printBoardState(gameState);
            }
        }
        
        ImGui::End();

        // Display remaining marbles count and time using ImGui overlays
        // Format for display
        std::stringstream marbleText, timeText;
        marbleText << "Marbles: " << gameState.remainingMarbles;
        timeText << "Time: " << gameState.elapsedSeconds / 60 << ":" 
                 << std::setfill('0') << std::setw(2) << gameState.elapsedSeconds % 60;
        
        // Display marbles count at top left
        ImGui::SetNextWindowPos(ImVec2(10, 10));
        ImGui::SetNextWindowSize(ImVec2(120, 40));
        ImGui::SetNextWindowBgAlpha(0.7f);
        ImGui::Begin("MarbleCounter", nullptr, 
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | 
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | 
                     ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings);
        ImGui::Text("%s", marbleText.str().c_str());
        ImGui::End();
        
        // Display time at top right
        ImGui::SetNextWindowPos(ImVec2(display_w - 120, 10));
        ImGui::SetNextWindowSize(ImVec2(110, 40));
        ImGui::SetNextWindowBgAlpha(0.7f);
        ImGui::Begin("GameTimer", nullptr, 
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | 
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | 
                     ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings);
        ImGui::Text("%s", timeText.str().c_str());
        ImGui::End();
        
        // Display notification if active
        if (gameState.showNotification) {
            ImGui::SetNextWindowPos(ImVec2(display_w/2 - 200, display_h - 100));
            ImGui::SetNextWindowSize(ImVec2(400, 70));
            ImGui::SetNextWindowBgAlpha(0.8f);
            
            ImGui::Begin("Notification", nullptr, 
                        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | 
                        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | 
                        ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings);
            
            ImGui::PushStyleColor(ImGuiCol_Text, gameState.notificationColor);
            ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ImGui::CalcTextSize(gameState.notificationMessage.c_str()).x) * 0.5f);
            ImGui::SetCursorPosY((ImGui::GetWindowHeight() - ImGui::CalcTextSize(gameState.notificationMessage.c_str()).y) * 0.5f);
            ImGui::Text("%s", gameState.notificationMessage.c_str());
            ImGui::PopStyleColor();
            
            ImGui::End();
        }

        // Handle mouse input for selecting marbles directly in the main loop
        bool mouseCurrentlyPressed = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
        
        // Process mouse click (press and release)
        if (mouseCurrentlyPressed && !mousePressed) {
            double xpos, ypos;
            glfwGetCursorPos(window, &xpos, &ypos);
            
            // Only handle the click if ImGui isn't using it
            if (!io.WantCaptureMouse && !gameState.gameOver) {
                handleMouseClick(gameState, xpos, ypos, display_w, display_h);
            } else if (DEBUG_MOUSE) {
                std::cout << "ImGui capturing mouse: click ignored" << std::endl;
            }
        }
        mousePressed = mouseCurrentlyPressed;

        // Rendering
        ImGui::Render();
        
        // Clear the screen
        glViewport(0, 0, display_w, display_h);
        glClearColor(clear_color.x, clear_color.y, clear_color.z, clear_color.w);
        glClear(GL_COLOR_BUFFER_BIT);
        
        // Use shader program
        glUseProgram(shaderProgram);
        
        // Draw the game board
        for (int row = 0; row < BOARD_SIZE; row++) {
            for (int col = 0; col < BOARD_SIZE; col++) {
                if (gameState.board[row][col] == INVALID) continue;
                
                // Calculate position
                float x = BOARD_OFFSET_X + col * CELL_SIZE * 1.2f;
                float y = BOARD_OFFSET_Y + row * CELL_SIZE * 1.2f;
                
                // Draw cell (square)
                glBindVertexArray(squareVAO);
                glUniform2f(offsetLoc, x, y);
                glUniform2f(scaleLoc, CELL_SIZE, CELL_SIZE);
                
                // Highlight selected cell
                if (gameState.hasSelection && gameState.selectedPos.row == row && gameState.selectedPos.col == col) {
                    glUniform3f(colorLoc, 0.9f, 0.7f, 0.2f); // Gold highlight
                } else {
                    glUniform3f(colorLoc, 0.3f, 0.3f, 0.4f); // Normal cell color
                }
                glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
                
                // Draw marble if present
                if (gameState.board[row][col] == MARBLE) {
                    glBindVertexArray(circleVAO);
                    glUniform2f(offsetLoc, x, y);
                    glUniform2f(scaleLoc, MARBLE_SIZE, MARBLE_SIZE);
                    glUniform3f(colorLoc, 0.8f, 0.1f, 0.1f); // Red marble
                    glDrawArrays(GL_TRIANGLE_FAN, 0, circleSegments);
                }
            }
        }
        
        // Render ImGui
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        // Swap front and back buffers
        glfwSwapBuffers(window);
    }

    // Cleanup
    glDeleteVertexArrays(1, &squareVAO);
    glDeleteBuffers(1, &squareVBO);
    glDeleteVertexArrays(1, &circleVAO);
    glDeleteBuffers(1, &circleVBO);
    glDeleteProgram(shaderProgram);
    
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}

// Helper functions implementation
void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

unsigned int compileShader(unsigned int type, const char* source) {
    unsigned int id = glCreateShader(type);
    glShaderSource(id, 1, &source, nullptr);
    glCompileShader(id);
    
    // Error checking
    int result;
    glGetShaderiv(id, GL_COMPILE_STATUS, &result);
    if (result == GL_FALSE) {
        int length;
        glGetShaderiv(id, GL_INFO_LOG_LENGTH, &length);
        char* message = (char*)alloca(length * sizeof(char));
        glGetShaderInfoLog(id, length, &length, message);
        std::cerr << "Failed to compile shader: " << message << std::endl;
        glDeleteShader(id);
        return 0;
    }
    
    return id;
}

unsigned int createShaderProgram(const char* vertexShaderSource, const char* fragmentShaderSource) {
    unsigned int program = glCreateProgram();
    unsigned int vs = compileShader(GL_VERTEX_SHADER, vertexShaderSource);
    unsigned int fs = compileShader(GL_FRAGMENT_SHADER, fragmentShaderSource);
    
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    
    // Error checking
    int result;
    glGetProgramiv(program, GL_LINK_STATUS, &result);
    if (result == GL_FALSE) {
        int length;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
        char* message = (char*)alloca(length * sizeof(char));
        glGetProgramInfoLog(program, length, &length, message);
        std::cerr << "Failed to link program: " << message << std::endl;
    }
    
    glDeleteShader(vs);
    glDeleteShader(fs);
    
    return program;
}

void createSquareVertices(float vertices[]) {
    // Define a square (CCW order)
    vertices[0] = -0.5f; vertices[1] = -0.5f;  // Bottom left
    vertices[2] = 0.5f;  vertices[3] = -0.5f;  // Bottom right
    vertices[4] = 0.5f;  vertices[5] = 0.5f;   // Top right
    vertices[6] = -0.5f; vertices[7] = 0.5f;   // Top left
}

void createCircleVertices(float vertices[], int segments) {
    const float PI = 3.14159265358979323846f;
    float angleStep = 2.0f * PI / segments;
    
    for (int i = 0; i < segments; i++) {
        float angle = i * angleStep;
        vertices[i * 2] = cos(angle) * 0.5f;
        vertices[i * 2 + 1] = sin(angle) * 0.5f;
    }
}