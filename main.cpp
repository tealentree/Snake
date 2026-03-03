#include <stdio.h>
#include <string.h>
#include <stdlib.h>

extern "C" {
#include "./SDL2-2.0.10/include/SDL.h"
#include "./SDL2-2.0.10/include/SDL_main.h"
}

#define SCREEN_WIDTH 560
#define SCREEN_HEIGHT 600
#define SNAKE_MOVE_SPEED 20
#define SPEEDUP_WAITING_TIME 30
#define BONUS_INTERVAL 7
#define SNAKE_LENGTH 5
#define DELAY 0.15
#define SPEEDUP_DELAY 0.1
#define BORDER_THICKNESS 10

typedef struct Position {
	int x, y;
} Position;

typedef struct Node {
	Position pos;
	Node* next;
} Node;

typedef struct Snake {
	SDL_Surface* head_sprite_up, * head_sprite_down, * head_sprite_left, * head_sprite_right;
	SDL_Surface* torso_sprite;
	Node* head;
	Node* tail;
	Position direction;
	double delay;
	int length;
	int points;
} Snake;

typedef struct Bonus {
	SDL_Surface* sprite;
	Position pos;
	double cooldown;
	bool active;
} Bonus;

typedef struct Point {
	SDL_Surface* sprite;
	Position pos;
} Point;

typedef struct Timer {
	double t1, t2, delta, worldTime;
	double moveTimer;
	double bonusTimer;
} Timer;

typedef struct Game {
	SDL_Window* window;
	SDL_Renderer* renderer;
	SDL_Surface* screen;
	SDL_Surface* charset;
	SDL_Texture* scrtex;
} Game;

typedef enum GameState {
	MAIN_MENU,
	IN_GAME,
	GAME_OVER
} GameState;

/*
 *
 *=========Linked List Management==========
 *
 */

 // Add a new node to the head of the list
void addHead(Node** head, Node** tail, Position newPos) {
	Node* newNode = (Node*)malloc(sizeof(Node));
	newNode->pos = newPos;
	newNode->next = *head;
	*head = newNode;

	if (*tail == NULL) {
		*tail = newNode; // If the list was empty
	}
}

// Remove the last node (tail)
void removeTail(Node** head, Node** tail) {
	if (!*head) return;

	if (*head == *tail) {
		free(*head);
		*head = *tail = NULL;
		return;
	}

	Node* temp = *head;
	while (temp->next && temp->next != *tail) {
		temp = temp->next;
	}
	free(*tail);
	*tail = temp;
	(*tail)->next = NULL;
}

// Free the entire linked list
void freeList(Node** head) {
	while (*head) {
		Node* temp = *head;
		*head = (*head)->next;
		free(temp);
	}
}

Node* traverse(Node* current) {
	return current ? current->next : NULL;
}

/*
 *
 *================CORE INITIALIZATION================
 *
 */

void InitSDL(Game* game) {
	if (SDL_Init(SDL_INIT_EVERYTHING) != 0) {
		printf("SDL_Init error: %s\n", SDL_GetError());
		exit(1);
	}

	if (SDL_CreateWindowAndRenderer(SCREEN_WIDTH, SCREEN_HEIGHT, 0, &game->window, &game->renderer) != 0) {
		printf("SDL_CreateWindowAndRenderer error: %s\n", SDL_GetError());
		SDL_Quit();
		exit(1);
	}

	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
	SDL_RenderSetLogicalSize(game->renderer, SCREEN_WIDTH, SCREEN_HEIGHT);
	SDL_SetWindowTitle(game->window, "SNAKE");
	SDL_SetRenderDrawColor(game->renderer, 255, 0, 0, 0);

	game->screen = SDL_CreateRGBSurface(0, SCREEN_WIDTH, SCREEN_HEIGHT, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000);
	game->scrtex = SDL_CreateTexture(game->renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SCREEN_WIDTH, SCREEN_HEIGHT);

	if (!game->screen || !game->scrtex) {
		printf("Screen or Texture creation error: %s\n", SDL_GetError());
		SDL_Quit();
		exit(1);
	}

	SDL_ShowCursor(SDL_DISABLE);
}

void InitScreen(Game* game) {
	game->window = NULL;
	game->renderer = NULL;
	game->screen = NULL;
	game->charset = NULL;
	game->scrtex = NULL;
}

void InitTimer(Timer* timer) {
	timer->t1 = SDL_GetTicks();
	timer->worldTime = 0;
	timer->bonusTimer = 0;
	timer->moveTimer = 0;
}

void InitSnake(Snake* snake) {
	snake->head = NULL;
	snake->tail = NULL;
	freeList(&snake->head);
	snake->delay = DELAY;
	snake->direction = { -SNAKE_MOVE_SPEED, 0 };
	snake->points = 0;
	snake->length = SNAKE_LENGTH;
	for (int i = 0; i < snake->length; i++) {
		addHead(&snake->head, &snake->tail, { SCREEN_WIDTH / 2 - i * SNAKE_MOVE_SPEED, SCREEN_HEIGHT / 2 });
	}
}


void InitBonus(Bonus* bonus) {
	bonus->active = false;
}


void InitGame(Snake* snake, Timer* timer, Bonus* bonus) {
	InitSnake(snake);
	InitTimer(timer);
	InitBonus(bonus);
}

/*
 *
 *=========Resource Management==========
 *
 */

SDL_Surface* LoadImage(const char* fileName) {
	SDL_Surface* image = SDL_LoadBMP(fileName);
	if (!image) {
		printf("SDL_LoadBMP(%s) error: %s\n", fileName, SDL_GetError());
	}
	return image;
}


void LoadAssets(Snake* snake, Point* point, Bonus* bonus, SDL_Surface** charset) {
	*charset = LoadImage("./cs8x8.bmp");
	snake->head_sprite_up = LoadImage("./snake_head_up.bmp");
	snake->head_sprite_down = LoadImage("./snake_head_down.bmp");
	snake->head_sprite_left = LoadImage("./snake_head_left.bmp");
	snake->head_sprite_right = LoadImage("./snake_head_right.bmp");
	snake->torso_sprite = LoadImage("./snake_torso.bmp");
	point->sprite = LoadImage("./point.bmp");
	bonus->sprite = LoadImage("./red_point.bmp");
}


void Cleanup(Game* game, Snake* snake, Point* point, Bonus* bonus) {
	if (game->charset) SDL_FreeSurface(game->charset);
	if (snake->head_sprite_up) SDL_FreeSurface(snake->head_sprite_up);
	if (snake->head_sprite_down) SDL_FreeSurface(snake->head_sprite_down);
	if (snake->head_sprite_left) SDL_FreeSurface(snake->head_sprite_left);
	if (snake->head_sprite_right) SDL_FreeSurface(snake->head_sprite_right);
	if (snake->torso_sprite) SDL_FreeSurface(snake->torso_sprite);
	if (point->sprite) SDL_FreeSurface(point->sprite);
	if (bonus->sprite) SDL_FreeSurface(bonus->sprite);
	if (game->screen) SDL_FreeSurface(game->screen);
	if (game->scrtex) SDL_DestroyTexture(game->scrtex);
	if (game->renderer) SDL_DestroyRenderer(game->renderer);
	if (game->window) SDL_DestroyWindow(game->window);
	SDL_Quit();
}

/*
 *
 *=====================DRAWING FUNCTIONS=========================
 *
 */

void DrawBorder(SDL_Surface* screen, Uint32 color) {
	SDL_Rect top = { 0, 0, SCREEN_WIDTH, BORDER_THICKNESS * 5 };
	SDL_Rect bottom = { 0, SCREEN_HEIGHT - BORDER_THICKNESS, SCREEN_WIDTH, BORDER_THICKNESS };
	SDL_Rect left = { 0, 0, BORDER_THICKNESS, SCREEN_HEIGHT };
	SDL_Rect right = { SCREEN_WIDTH - BORDER_THICKNESS, 0, BORDER_THICKNESS, SCREEN_HEIGHT };

	SDL_FillRect(screen, &top, color);
	SDL_FillRect(screen, &bottom, color);
	SDL_FillRect(screen, &left, color);
	SDL_FillRect(screen, &right, color);
}

void DrawString(SDL_Surface* screen, int x, int y, const char* text, SDL_Surface* charset) {
	int px, py, c;
	SDL_Rect s, d;
	s.w = 8;
	s.h = 8;
	d.w = 8;
	d.h = 8;
	while (*text) {
		c = *text & 255;
		px = (c % 16) * 8;
		py = (c / 16) * 8;
		s.x = px;
		s.y = py;
		d.x = x;
		d.y = y;
		SDL_BlitSurface(charset, &s, screen, &d); // Draw character
		x += 8; // Move to the next character position
		text++;
	}
}

void DrawTextInfo(SDL_Surface* screen, SDL_Surface* charset, double worldTime, Snake snake) {
	char text[128];
	sprintf(text, "Time = %.1lf s, Points = %d, Length = %d", worldTime, snake.points, snake.length);
	DrawString(screen, screen->w / 2 - strlen(text) * 8 / 2, 10, text, charset);
	sprintf(text, "Requirements: 1-4 ABCD");
	DrawString(screen, screen->w / 2 - strlen(text) * 8 / 2, 20, text, charset);
}

void DrawPoint(SDL_Surface* screen, SDL_Surface* pointImage, Position point) {
	SDL_Rect dest = { point.x - pointImage->w / 2, point.y - pointImage->h / 2, pointImage->w, pointImage->h };
	SDL_BlitSurface(pointImage, NULL, screen, &dest);
}

void DrawBonusPoint(SDL_Surface* screen, SDL_Surface* bonusPointImage, Position bonusPoint) {
	SDL_Rect dest = { bonusPoint.x - bonusPointImage->w / 2, bonusPoint.y - bonusPointImage->h / 2, bonusPointImage->w, bonusPointImage->h };
	SDL_BlitSurface(bonusPointImage, NULL, screen, &dest);
}

void DrawProgressBar(SDL_Surface* screen, double progress, int x, int y, int width, int height) {
	SDL_Rect bgBar = { x, y, width, height };
	SDL_FillRect(screen, &bgBar, SDL_MapRGB(screen->format, 100, 230,  100));

	SDL_Rect fgBar = { x, y, (int)(width * progress), height };
	SDL_FillRect(screen, &fgBar, SDL_MapRGB(screen->format, 255, 255, 255));
}

/*
 *
 *=========Snake Movement and Collision==========
 *
 */

int HandleSnakeControls(SDL_Event event, Position* direction) {
	if (event.type == SDL_QUIT) {
		return 1; // Quit
	}
	if (event.type == SDL_KEYDOWN) {
		switch (event.key.keysym.sym) {
		case SDLK_UP:
			if (direction->y == 0) { // Prevent reversing direction
				direction->x = 0;
				direction->y = -SNAKE_MOVE_SPEED;
			}
			break;
		case SDLK_DOWN:
			if (direction->y == 0) {
				direction->x = 0;
				direction->y = SNAKE_MOVE_SPEED;
			}
			break;
		case SDLK_LEFT:
			if (direction->x == 0) {
				direction->x = -SNAKE_MOVE_SPEED;
				direction->y = 0;
			}
			break;
		case SDLK_RIGHT:
			if (direction->x == 0) {
				direction->x = SNAKE_MOVE_SPEED;
				direction->y = 0;
			}
			break;
		case SDLK_ESCAPE:
			return 1; // Quit
		}
	}
	return 0;
}

void HandleSnakeMovement(Node** head, Node** tail, Position* direction) {

	Position newHeadPos = { (*head)->pos.x + direction->x, (*head)->pos.y + direction->y }; // Current head position

	if (newHeadPos.x <= BORDER_THICKNESS) {
		if (newHeadPos.y == BORDER_THICKNESS * 6)
		{
			direction->x = 0;
			direction->y = SNAKE_MOVE_SPEED;
		}
		else
		{
			direction->x = 0;
			direction->y = -SNAKE_MOVE_SPEED;
		}
		newHeadPos.x = (*head)->pos.x + direction->x;
		newHeadPos.y = (*head)->pos.y + direction->y;
	}
	if (newHeadPos.x >= SCREEN_WIDTH - BORDER_THICKNESS) {
		if (newHeadPos.y == SCREEN_HEIGHT - (BORDER_THICKNESS * 2))
		{
			direction->x = 0;
			direction->y = -SNAKE_MOVE_SPEED;
		}
		else
		{
			direction->x = 0;
			direction->y = SNAKE_MOVE_SPEED;
		}
		newHeadPos.x = (*head)->pos.x + direction->x;
		newHeadPos.y = (*head)->pos.y + direction->y;
	}
	if (newHeadPos.y <= BORDER_THICKNESS * 4) {
		if (newHeadPos.x == SCREEN_WIDTH - (BORDER_THICKNESS * 2))
		{
			direction->x = -SNAKE_MOVE_SPEED;
			direction->y = 0;
		}
		else
		{
			direction->x = SNAKE_MOVE_SPEED;
			direction->y = 0;
		}
		newHeadPos.x = (*head)->pos.x + direction->x;
		newHeadPos.y = (*head)->pos.y + direction->y;
	}
	if (newHeadPos.y >= SCREEN_HEIGHT - BORDER_THICKNESS) {
		if (newHeadPos.x == BORDER_THICKNESS * 2)
		{
			direction->x = SNAKE_MOVE_SPEED;
			direction->y = 0;
		}
		else
		{
			direction->x = -SNAKE_MOVE_SPEED;
			direction->y = 0;
		}
		newHeadPos.x = (*head)->pos.x + direction->x;
		newHeadPos.y = (*head)->pos.y + direction->y;
	}

	// Add new head position
	addHead(head, tail, newHeadPos);

	// Remove the tail to maintain length
	removeTail(head, tail);
}

void DrawSnake(SDL_Surface* screen, Snake* snake) {
	Node* current = snake->head;
	bool isHead = true;
	SDL_Surface* head_sprite = NULL;

	// Different head sprites managing (depending on direction)
	if (snake->direction.y == -SNAKE_MOVE_SPEED)
	{
		head_sprite = snake->head_sprite_up;
	} else if (snake->direction.y == SNAKE_MOVE_SPEED) {
		head_sprite = snake->head_sprite_down;
	} else if (snake->direction.x == -SNAKE_MOVE_SPEED)
	{
		head_sprite = snake->head_sprite_left;
	} else if (snake->direction.x == SNAKE_MOVE_SPEED)
	{
		head_sprite = snake->head_sprite_right;
	}

	while (current) {
		SDL_Rect dest = { current->pos.x - snake->torso_sprite->w / 2, current->pos.y - snake->torso_sprite->h / 2, snake->torso_sprite->w, snake->torso_sprite->h };
		SDL_BlitSurface(isHead ? head_sprite : snake->torso_sprite, NULL, screen, &dest);

		current = traverse(current);
		isHead = false;
	}
}

bool CheckCollision(Node* head) {
	Node* current = head->next; // Start checking from the second node

	while (current) {
		if (head->pos.x == current->pos.x && head->pos.y == current->pos.y) {
			return true; // Collision detected
		}
		current = current->next;
	}

	return false; // No collision
}

/*
 *
 *=====================POINT MECHANICS=======================
 *
 */

Position GenerateRandomPoint() {
	Position point = {
		2 * BORDER_THICKNESS + (rand() % ((SCREEN_WIDTH - 4 * BORDER_THICKNESS) / SNAKE_MOVE_SPEED)) * SNAKE_MOVE_SPEED,
		BORDER_THICKNESS*6 + (rand() % ((SCREEN_HEIGHT - BORDER_THICKNESS * 6) / SNAKE_MOVE_SPEED)) * SNAKE_MOVE_SPEED
	};
	return point;
}

void HandleBonusMechanics(Bonus* bonus, Timer* timer)
{
	if (bonus->active) {
		timer->bonusTimer += timer->delta;

		if (timer->bonusTimer >= BONUS_INTERVAL) {
			bonus->active = false;
			bonus->cooldown = (rand() % 16) + 5; // Cooldown between 5-20 seconds
		}
	}
	else {
		bonus->cooldown -= timer->delta;

		if (bonus->cooldown <= 0.0) {
			// Generate new bonus
			bonus->active = true;
			timer->bonusTimer = 0.0;
			bonus->pos = GenerateRandomPoint();
		}
	}
}

void ShortenSnake(Snake* snake) {
	int cells = rand() % (snake->length - SNAKE_LENGTH - 1);
	for (int i = 0; i < cells; i++) {
		if (snake->length == SNAKE_LENGTH) break;
		removeTail(&(snake->head), &(snake->tail));
		snake->length--;
	}
}

void PointCollision(Snake* snake, Point* point)
{
	if (snake->head->pos.x == point->pos.x && snake->head->pos.y == point->pos.y) {
		addHead(&snake->head, &snake->tail, point->pos);
		snake->points++;
		snake->length++;
		point->pos = GenerateRandomPoint();
	}
}

void BonusCollision(Snake* snake, Bonus* bonus)
{
	if (bonus->active && snake->head->pos.x == bonus->pos.x && snake->head->pos.y == bonus->pos.y) {
		snake->points += 2; // Bonus points
		if (rand() % 2 == 0 || snake->delay >= 0.18) {
			ShortenSnake(snake);
		}
		else {
			snake->delay += 0.02; // Slow down the snake
		}
		bonus->active = false; // Remove bonus
		bonus->cooldown = bonus->cooldown = (rand() % 16) + 5; // Cooldown before next bonus
	}
}

void HandleDrawing(Game game, Point point, Bonus bonus, Timer timer, Snake snake)
{
	Uint32 borderColor = SDL_MapRGB(game.screen->format, 100, 100, 100);
	DrawBorder(game.screen, borderColor);
	DrawPoint(game.screen, point.sprite, point.pos);
	if (bonus.active) {
		DrawBonusPoint(game.screen, bonus.sprite, bonus.pos);
		double progress = 1.0 - (timer.bonusTimer / BONUS_INTERVAL);
		DrawProgressBar(game.screen, progress, 150, 30, game.screen->w - 300, 20);
	}
	DrawSnake(game.screen, &snake);
	DrawTextInfo(game.screen, game.charset, timer.worldTime, snake);
}

/*
 *
 *================GAME MECHANICS==================
 *
 */

void TimingFunction(Timer* timer) {
	timer->t2 = SDL_GetTicks();
	timer->delta = (timer->t2 - timer->t1) * 0.001;
	timer->t1 = timer->t2;
	timer->worldTime += timer->delta;
	timer->moveTimer += timer->delta;
}

void DrawMainMenu(Game* game) {
	SDL_FillRect(game->screen, NULL, SDL_MapRGB(game->screen->format, 0x00, 0x00, 0x00));
	DrawString(game->screen, SCREEN_WIDTH / 2 - 4 * 8, SCREEN_HEIGHT / 2 - 32, "SNAKE GAME", game->charset);
	DrawString(game->screen, SCREEN_WIDTH / 2 - 8 * 8, SCREEN_HEIGHT / 2, "Press N to Start", game->charset);
	DrawString(game->screen, SCREEN_WIDTH / 2 - 8 * 8, SCREEN_HEIGHT / 2 + 32, "Press ESC to Quit", game->charset);
	SDL_UpdateTexture(game->scrtex, NULL, game->screen->pixels, game->screen->pitch);
	SDL_RenderClear(game->renderer);
	SDL_RenderCopy(game->renderer, game->scrtex, NULL, NULL);
	SDL_RenderPresent(game->renderer);
}

int HandleMenuControlls(GameState* gameState, Snake* snake, Timer* timer, Bonus* bonus) {
	SDL_Event event;
	while (SDL_PollEvent(&event)) {
		if (event.type == SDL_QUIT) return 1;
		if (event.type == SDL_KEYDOWN) {
			if (event.key.keysym.sym == SDLK_ESCAPE) return 1;
			if (event.key.keysym.sym == SDLK_n) {
				InitGame(snake, timer, bonus);
				*gameState = IN_GAME;
			}
		}
	}
	return 0;
}

void RunMainMenu(Game* game, GameState* gameState, Snake* snake, Timer* timer, Bonus* bonus, int* quit) {
	DrawMainMenu(game);
	*quit = HandleMenuControlls(gameState, snake, timer, bonus);
}

void DrawGameOver(Game* game) {
	SDL_FillRect(game->screen, NULL, SDL_MapRGB(game->screen->format, 0x00, 0x00, 0x00));
	DrawString(game->screen, SCREEN_WIDTH / 2 - 6 * 8, SCREEN_HEIGHT / 2 - 32, "GAME OVER", game->charset);
	DrawString(game->screen, SCREEN_WIDTH / 2 - 8 * 8, SCREEN_HEIGHT / 2, "Press N to Restart", game->charset);
	DrawString(game->screen, SCREEN_WIDTH / 2 - 8 * 8, SCREEN_HEIGHT / 2 + 32, "Press ESC to Quit", game->charset);
	SDL_UpdateTexture(game->scrtex, NULL, game->screen->pixels, game->screen->pitch);
	SDL_RenderClear(game->renderer);
	SDL_RenderCopy(game->renderer, game->scrtex, NULL, NULL);
	SDL_RenderPresent(game->renderer);
}

int HandleGameOverControlls(GameState* gameState) {
	SDL_Event event;
	while (SDL_PollEvent(&event)) {
		if (event.type == SDL_QUIT) return 1; // QUIT
		if (event.type == SDL_KEYDOWN) {
			if (event.key.keysym.sym == SDLK_ESCAPE) return 1; // QUIT
			if (event.key.keysym.sym == SDLK_n) *gameState = MAIN_MENU;
		}
	}
	return 0;
}

void RunGameOver(Game* game, GameState* gameState, int* quit) {
	DrawGameOver(game);
	*quit = HandleGameOverControlls(gameState);
}

void RunGameLoop(Game* game, GameState* gameState, Snake* snake, Point* point, Bonus* bonus, Timer* timer, int* quit) {
	bool isActiveSpeedUp = false;

	point->pos = GenerateRandomPoint();
	bonus->pos = GenerateRandomPoint();

	while (*gameState == IN_GAME) {
		TimingFunction(timer);

		HandleBonusMechanics(bonus, timer);

		// Event handling
		SDL_Event event;
		while (SDL_PollEvent(&event)) {
			*quit = HandleSnakeControls(event, &snake->direction);
			if (*quit) {
				*gameState = MAIN_MENU;
				return;
			}
		}

		// Speedup logic
		if (timer->worldTime >= SPEEDUP_WAITING_TIME && !isActiveSpeedUp) {
			snake->delay = SPEEDUP_DELAY;
			isActiveSpeedUp = true;
		}

		// Snake movement and collision check
		if (timer->moveTimer >= snake->delay) {
			timer->moveTimer -= snake->delay;
			HandleSnakeMovement(&snake->head, &snake->tail, &snake->direction);

			if (CheckCollision(snake->head)) {
				*gameState = GAME_OVER;
				return;
			}
			PointCollision(snake, point);
			BonusCollision(snake, bonus);
		}


		// Clear the screen
		SDL_FillRect(game->screen, NULL, SDL_MapRGB(game->screen->format, 0x00, 0x00, 0x00));

		// Draw game elements
		HandleDrawing(*game, *point, *bonus, *timer, *snake);

		// Update screen
		SDL_UpdateTexture(game->scrtex, NULL, game->screen->pixels, game->screen->pitch);
		SDL_RenderClear(game->renderer);
		SDL_RenderCopy(game->renderer, game->scrtex, NULL, NULL);
		SDL_RenderPresent(game->renderer);
	}
}

int main(int argc, char** argv) {
	GameState gameState = MAIN_MENU;
	Snake snake;
	Bonus bonus;
	Point point;
	Timer timer;
	Game game;

	InitScreen(&game);
	InitSDL(&game);
	LoadAssets(&snake, &point, &bonus, &game.charset);

	int quit = 0;

	while (!quit) {
		switch (gameState) {
		case MAIN_MENU:
			RunMainMenu(&game, &gameState, &snake, &timer, &bonus, &quit);
			break;

		case IN_GAME:
			RunGameLoop(&game, &gameState, &snake, &point, &bonus, &timer, &quit);
			break;

		case GAME_OVER:
			RunGameOver(&game, &gameState, &quit);
			break;
		}
	}

	Cleanup(&game, &snake, &point, &bonus);
	freeList(&snake.head);

	return 0;
}