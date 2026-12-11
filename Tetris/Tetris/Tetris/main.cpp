#include <cstdlib>
#include <conio.h>
#include <windows.h>
#include <iostream>
#include <vector>
#include <ctime>

#include "tetris.h"

// 方块落地后的完整流程：锁定 → 消行动画 → 消行 → 计分/升级 → 生成下一块
// 返回 false 表示新方块在出生点放不下（游戏结束）
static bool lock_and_spawn(int& score, int& lines, int& level, int& drop_frames) {
	lock();

	// 消行前的闪烁动画：把满行暂时标成 '='，显示一小会儿再真正删除
	bool any_full = false;
	for (int i = 0; i < board_h; i++) {
		bool full = true;
		for (int j = 0; j < board_w; j++) {
			if (board[i][j] == '*') { full = false; break; }
		}
		if (full) {
			for (int j = 0; j < board_w; j++) board[i][j] = '=';
			any_full = true;
		}
	}
	if (any_full) {
		system("cls");
		draw_board(score, level, lines);
		Sleep(80);   // 让玩家看清即将消除的行
	}

	int cleared = clear_lines();

	if (cleared > 0) {
		// 一次消 1/2/3/4 行的基础分，再乘以当前等级
		static const int points[5] = { 0, 100, 300, 500, 800 };
		score += points[cleared] * level;
		lines += cleared;
		level = lines / 10 + 1;   // 每 10 行升一级

		// 等级提高后加快下落速度，最快 6 帧一格
		drop_frames = 30 - (level - 1) * 3;
		if (drop_frames < 6) drop_frames = 6;
	}

	spawn_next();
	return can_place(piece.row, piece.col);   // 出生点被占 → 游戏结束
}

int main() {
	// 开启控制台的 ANSI 颜色支持（Windows 10 及以上）
	HANDLE h_out = GetStdHandle(STD_OUTPUT_HANDLE);
	DWORD console_mode = 0;
	if (GetConsoleMode(h_out, &console_mode)) {
		SetConsoleMode(h_out, console_mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
	}

	build_rotations();                                // 预计算所有方块的旋转态
	srand((unsigned)time(nullptr));                   // 用当前时间做随机种子
	init_piece_source();                              // 初始化 7-bag 随机源
	spawn_next();                                     // 生成第一个方块，并准备下一块

	int score = 0;              // 总分
	int lines = 0;              // 累计消行数
	int level = 1;              // 等级：每消 10 行升 1 级
	int drop_frames = 30;       // 每多少帧自动下落一格（等级越高越小）
	int lock_timer = 0;                 // 落地缓冲计时器
	const int lock_delay_frames = 30;   // 落地后约 300ms 内还能移动/旋转

	draw_board(score, level, lines);

	int frame = 0;          // 重力计时器：每帧 +1
	bool dirty = false;     // 只有状态变化时才重画，避免闪屏
	bool paused = false;    // 是否暂停

	while (true) {
		bool game_over = false;

		// ---------- 1. 键盘输入 ----------
		if (_kbhit()) {
			char key = _getch();
			if (key == 'p') {
				paused = !paused;   // P 键暂停 / 继续
				dirty = true;
			}
			else if (key == 'q') {
				break;              // 退出游戏
			}
			else if (!paused) {
				if (key == 'a' && can_place(piece.row, piece.col - 1)) {
					piece.col--;    // 左移
					lock_timer = 0; // 成功移动，重置落地缓冲
					dirty = true;
				}
				else if (key == 'd' && can_place(piece.row, piece.col + 1)) {
					piece.col++;    // 右移
					lock_timer = 0;
					dirty = true;
				}
				else if (key == 's' && can_place(piece.row + 1, piece.col)) {
					piece.row++;    // 手动加速下落
					lock_timer = 0;
					dirty = true;
				}
				else if (key == 'w') {
					if (try_rotate()) lock_timer = 0;   // 旋转成功也重置缓冲
					dirty = true;
				}
				else if (key == 'c') {
					// 暂存 / 交换当前方块（每个方块限一次）
					if (try_hold()) {
						game_over = !can_place(piece.row, piece.col);
						frame = 0;
						lock_timer = 0;
						dirty = true;
					}
				}
				else if (key == ' ') {
					// 硬降：直接落到底，然后立刻锁定
					hard_drop();
					game_over = !lock_and_spawn(score, lines, level, drop_frames);
					frame = 0;
					lock_timer = 0;
					dirty = true;
				}
			}
		}

		// ---------- 2. 重力：数够帧数就下落一格（暂停时冻结） ----------
		if (!game_over && !paused && ++frame >= drop_frames) {
			frame = 0;
			if (can_place(piece.row + 1, piece.col)) {
				piece.row++;    // 能落就落
				dirty = true;
			}
		}

		// ---------- 3. 落地缓冲（Lock Delay） ----------
		// 方块落不下去后不立刻锁定，给玩家一小段时间调整位置
		if (!game_over && !paused) {
			if (can_place(piece.row + 1, piece.col)) {
				lock_timer = 0;     // 还能往下，不进入倒计时
			}
			else if (++lock_timer >= lock_delay_frames) {
				lock_timer = 0;
				frame = 0;
				game_over = !lock_and_spawn(score, lines, level, drop_frames);
				dirty = true;
			}
		}

		// ---------- 4. 游戏结束 ----------
		if (game_over) {
			system("cls");
			std::cout << "Game Over\n";
			std::cout << "Final Score: " << score << "\n";
			break;
		}

		// ---------- 5. 重绘 ----------
		if (dirty) {
			system("cls");
			draw_board(score, level, lines);
			if (paused) std::cout << "\n-- PAUSED (press P to resume) --\n";
			dirty = false;
		}

		Sleep(10);   // 控制帧率：每帧约 10ms，即约 100 帧/秒
	}
	return 0;
}
