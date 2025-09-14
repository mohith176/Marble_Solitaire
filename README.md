
# Marble Solitaire

Marble Solitaire is a classic single-player board game where the objective is to remove all but one marble from the board by jumping over adjacent marbles. This implementation of Marble Solitaire is built using C++, OpenGL, and Dear ImGui for rendering and user interaction.

---

## Features

- **Interactive Gameplay**: Click on marbles to select and move them.
- **Undo/Redo Functionality**: Undo or redo your moves to refine your strategy.
- **Game Notifications**: Real-time feedback on valid/invalid moves and game state.
- **Dynamic Board Rendering**: Smooth rendering of the board and marbles using OpenGL.
- **Game Timer**: Tracks the time taken to complete the game.
- **Customizable Controls**: Restart the game or start a new one at any time.

---

## How to Play

1. **Objective**: The goal is to leave only one marble on the board.
2. **Valid Moves**:
   - Select a marble by clicking on it.
   - Move the selected marble by jumping over an adjacent marble into an empty space.
   - The marble that is jumped over will be removed from the board.
3. **Game Rules**:
   - Moves can only be made horizontally or vertically (not diagonally).
   - You can only jump over one marble at a time.
4. **Winning the Game**:
   - You win if only one marble remains on the board.
   - If no valid moves are left and more than one marble remains, the game is over.

---

## Controls

- **Left Mouse Click**: Select a marble or move the selected marble.
- **Undo Button**: Undo the last move.
- **Redo Button**: Redo the last undone move.
- **Restart Button**: Restart the current game.
- **New Game Button**: Start a new game.

---

## Brief Description

This project implements a Marble Solitaire game using OpenGL and Dear ImGui for the graphical user interface. The game allows users to interact with the board, make moves, undo/redo actions, and receive notifications.

## Incorporation of ImGui

Dear ImGui is integrated into the project to provide a user-friendly interface for game controls and notifications. The following steps outline how ImGui is incorporated:

1. **Initialization**: ImGui is initialized in the `main` function using `ImGui::CreateContext()`, and the platform/renderer bindings are set up with `ImGui_ImplGlfw_InitForOpenGL` and `ImGui_ImplOpenGL3_Init`.

2. **Frame Handling**: In the main loop, ImGui frames are created and rendered using `ImGui_ImplOpenGL3_NewFrame`, `ImGui_ImplGlfw_NewFrame`, and `ImGui::NewFrame`.

3. **Game Controls**: ImGui windows are used to display game controls, such as buttons for starting a new game, undoing/redoing moves, and displaying the remaining marbles and elapsed time.

4. **Notifications**: Notifications are shown using ImGui windows with custom messages and colors to inform the player about game events, such as invalid moves or game over status.

5. **Rendering**: ImGui's rendering function `ImGui_ImplOpenGL3_RenderDrawData` is called to render the ImGui interface on top of the OpenGL game rendering.

## Observations on Effort Required

1. **Setting Up ImGui**: Integrating ImGui required setting up the context, platform, and renderer bindings, which was straightforward but required careful attention to initialization and cleanup.

2. **Creating Game Controls**: Designing the game control panel with ImGui was relatively easy, thanks to ImGui's intuitive API. However, ensuring that the controls interacted correctly with the game state required additional effort.

3. **Handling Notifications**: Implementing notifications with ImGui was simple, but managing the timing and display logic to ensure notifications appeared and disappeared correctly required careful handling.

4. **Mouse Input Handling**: Ensuring that mouse input was correctly processed by both ImGui and the game logic required additional checks to prevent conflicts, especially when ImGui windows were active.

## Instructions to Run the Code

 1) Go to the build directory (if the build is not there, just click the build button in VSCode)
 2) Run the executable:
```sh
./Assgn_1
```
 (OR)

You can just click on launch button in Vscode