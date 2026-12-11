#include "tetris.h"

#include <cstdlib>
#include <iostream>

// ======================= 全局数据定义 =======================

// 棋盘：20 行 × 10 列，'*' 表示空格，'#' 表示已锁定的方块
std::vector<std::vector<char>> board(board_h, std::vector<char>(board_w, '*'));

// 7 种方块的基础形状：每个方块 4 个格子，每个格子写成 {行偏移, 列偏移}
std::vector<std::vector<std::vector<int>>> shape =
{ { {0,0},{0,1},{1,1},{1,0}   },   // 0: O 型（正方形）
  { {0,0},{1,0},{1,1},{1,2}   },   // 1: J 型
  { {0,0},{1,-1},{1,0},{1,1}  },   // 2: T 型
  { {0,0},{1,-2},{1,-1},{1,0} },   // 3: L 型
  { {0,0},{0,1},{0,2},{0,3}   },   // 4: I 型（长条）
  { {0,0},{1,0},{1,1},{2,1}   },   // 5: S 型
  { {0,0},{1,0},{1,-1},{2,-1} }    // 6: Z 型
};

// 由基础形状生成 4 个旋转态
// 第 k 个状态 = 基础形状连续顺时针转 k 次，每次变换为 (行,列) → (列, -行)
// 转完后把偏移平移到左上角（最小行/列归零），保证偏移不会出现负数
std::vector<std::vector<std::vector<int>>> make_rotations(
	const std::vector<std::vector<int>>& base) {
	std::vector<std::vector<std::vector<int>>> states;
	for (int k = 0; k < 4; k++) {
		std::vector<std::vector<int>> cur;
		int min_r = 0, min_c = 0;
		bool first = true;
		for (const auto& rc : base) {
			// 把这一格连续转 k 次 90°
			int r = rc[0], c = rc[1];
			for (int t = 0; t < k; t++) {
				int nr = c, nc = -r;
				r = nr; c = nc;
			}
			cur.push_back({ r, c });
			// 顺便记录最小行/列，用于后面的平移
			if (first) { min_r = r; min_c = c; first = false; }
			else {
				if (r < min_r) min_r = r;
				if (c < min_c) min_c = c;
			}
		}
		// 整体平移，使最小行/列都变成 0
		for (auto& rc : cur) { rc[0] -= min_r; rc[1] -= min_c; }
		states.push_back(cur);
	}
	return states;
}

// rot_shape[类型][旋转态] = 该状态下 4 个格子的偏移
std::vector<std::vector<std::vector<std::vector<int>>>> rot_shape;

// 在游戏开始前调用一次，填好所有方块的旋转表
void build_rotations() {
	rot_shape.clear();
	for (const auto& s : shape) rot_shape.push_back(make_rotations(s));
}

// 当前方块的全局状态
Piece piece;

// ======================= 游戏函数实现 =======================

// 渲染时判断某个格子是否被当前方块覆盖
bool in_block(int row, int col) {
	for (const auto& rc : rot_shape[piece.type][piece.rot]) {
		if (row == piece.row + rc[0] && col == piece.col + rc[1]) return true;
	}
	return false;
}

// 碰撞检测：先检查是否越界，再检查该格是否已被锁定方块占用
bool can_place(int row, int col) {
	for (const auto& rc : rot_shape[piece.type][piece.rot]) {
		int r = row + rc[0], c = col + rc[1];
		if (r < 0 || r >= board_h || c < 0 || c >= board_w) return false;
		if (board[r][c] != '*') return false;
	}
	return true;
}

// 方块落定：把它当前的 4 个格子写进棋盘
void lock() {
	for (const auto& rc : rot_shape[piece.type][piece.rot]) {
		int r = piece.row + rc[0], c = piece.col + rc[1];
		board[r][c] = (char)('0' + piece.type);   // 存方块类型，渲染时据此上色
	}
}

// 旋转受阻时依次尝试的微调位置（墙踢）
// 每项是 {行偏移, 列偏移}，行向下为正：先原地，再左右各 1/2 格，最后向上 1/2 格
static const int kick_offsets[][2] = {
	{ 0,  0},   // 原地转
	{ 0, -1},   // 左移 1
	{ 0,  1},   // 右移 1
	{ 0, -2},   // 左移 2
	{ 0,  2},   // 右移 2
	{-1,  0},   // 上移 1
	{-2,  0}    // 上移 2
};

// 旋转：先转一格，再依次尝试上面的微调位置；全部放不下才还原
// 返回 true 表示旋转成功
bool try_rotate() {
	int old_rot = piece.rot;
	piece.rot = (piece.rot + 1) % 4;

	for (const auto& k : kick_offsets) {
		int nr = piece.row + k[0];
		int nc = piece.col + k[1];
		if (can_place(nr, nc)) {
			piece.row = nr;   // 采用这个微调位置
			piece.col = nc;
			return true;
		}
	}

	piece.rot = old_rot;      // 所有尝试都失败，转回原状
	return false;
}

// 硬降：方块一直下移直到不能再落，返回下落的格数（锁定由调用方处理）
int hard_drop() {
	int dropped = 0;
	while (can_place(piece.row + 1, piece.col)) {
		piece.row++;
		dropped++;
	}
	return dropped;
}

// 消除所有满行，返回这次消掉的行数（给计分用）
int clear_lines() {
	int cleared = 0;
	// 从下往上扫，删掉一行后上面的行会下移
	for (int i = board_h - 1; i >= 0; i--) {
		bool full = true;
		for (int j = 0; j < board_w; j++) {
			if (board[i][j] == '*') { full = false; break; }
		}
		if (full) {
			board.erase(board.begin() + i);
			board.insert(board.begin(), std::vector<char>(board_w, '*'));
			cleared++;
			i++;   // 抵消循环里的 i--，让下移后的这一行重新检查
		}
	}
	return cleared;
}

// 每种方块的颜色（ANSI 前景色），顺序与 shape 一致
static const char* piece_colors[] = {
	"\x1b[33m",   // 0: O 黄色
	"\x1b[34m",   // 1: J 蓝色
	"\x1b[35m",   // 2: T 紫色
	"\x1b[93m",   // 3: L 亮黄
	"\x1b[36m",   // 4: I 青色
	"\x1b[32m",   // 5: S 绿色
	"\x1b[31m"    // 6: Z 红色
};
static const char* color_reset = "\x1b[0m";   // 恢复默认颜色

// 打印棋盘的一个格子：空格 / 消行闪烁标记 / 按方块类型上色
static void print_board_cell(char c) {
	if (c == '*') { std::cout << '*'; return; }
	if (c == '=') { std::cout << "\x1b[97m" << '=' << color_reset; return; }   // 消行闪烁：亮白
	int t = c - '0';
	if (t >= 0 && t < (int)(sizeof(piece_colors) / sizeof(piece_colors[0])))
		std::cout << piece_colors[t] << '#' << color_reset;
	else
		std::cout << c;
}

// 打印预览区的一个格子（type 为 -1 时全是点）
static void print_preview_cell(int type, int r, int c) {
	if (type >= 0) {
		for (const auto& rc : rot_shape[type][0]) {   // 预览固定用旋转态 0
			if (r == rc[0] && c == rc[1]) {
				std::cout << piece_colors[type] << '#' << color_reset;
				return;
			}
		}
	}
	std::cout << '.';
}

// 画棋盘，并在右侧显示分数、等级、消行、下一块和暂存块
void draw_board(int score, int level, int lines) {
	for (int i = 0;i < board_h;i++) {
		for (int j = 0;j < board_w;j++) {
			// 当前正在操作的方块覆盖在棋盘之上显示
			char c = in_block(i, j) ? (char)('0' + piece.type) : board[i][j];
			print_board_cell(c);
		}
		// 右侧信息栏
		if (i == 0) std::cout << "   Score: " << score;
		else if (i == 2) std::cout << "   Level: " << level;
		else if (i == 4) std::cout << "   Lines: " << lines;
		else if (i == 6) std::cout << "   Next:";
		else if (i >= 7 && i <= 10) {
			std::cout << "   ";
			for (int c = 0; c < 4; c++) print_preview_cell(next_type, i - 7, c);
		}
		else if (i == 12) std::cout << "   Hold:";
		else if (i >= 13 && i <= 16) {
			std::cout << "   ";
			for (int c = 0; c < 4; c++) print_preview_cell(hold_type, i - 13, c);
		}
		std::cout << "\n";
	}
}

// 生成方块：设置类型和位置，旋转态归零
void spawn(int type,int row, int col) {
	piece = { type,row,col,0 };
}

// ======================= 7-bag 随机源 =======================
// 7-bag：把 7 种方块各放一份进"袋子"，洗乱后依次取出，取空再装袋。
// 好处：连续 7 块中每种方块恰好出现一次，不会长时间等不到 I 块。
static std::vector<int> bag;   // 袋子（static：只在本文件内使用）
int next_type = 0;             // 下一块的类型，用于 HUD 预览

// 从袋中取一个方块类型；袋子空了就先装袋并洗牌（Fisher-Yates）
static int take_from_bag() {
	if (bag.empty()) {
		for (int t = 0; t < (int)shape.size(); t++) bag.push_back(t);
		for (int i = (int)bag.size() - 1; i > 0; i--) {
			int j = rand() % (i + 1);
			int tmp = bag[i];   // 交换 bag[i] 和 bag[j]
			bag[i] = bag[j];
			bag[j] = tmp;
		}
	}
	int t = bag.back();
	bag.pop_back();
	return t;
}

// 游戏开始时调用一次：装袋并取出第一块作为"下一块"
void init_piece_source() {
	bag.clear();
	next_type = take_from_bag();
}

// ======================= 暂存（Hold） =======================
int hold_type = -1;              // 暂存区的方块类型，-1 表示空
static bool hold_used = false;   // 当前方块是否已用过暂存（每块限一次）

// 生成预览中的方块，并立刻从袋中取出新的下一块
void spawn_next() {
	spawn(next_type, 0, board_w / 2);
	next_type = take_from_bag();
	hold_used = false;   // 新方块可以再次暂存
}

// 尝试暂存/交换当前方块；返回 false 表示这块已经用过了
bool try_hold() {
	if (hold_used) return false;

	if (hold_type == -1) {
		// 暂存区为空：收起当前方块，把"下一块"提上来
		hold_type = piece.type;
		spawn(next_type, 0, board_w / 2);
		next_type = take_from_bag();
	}
	else {
		// 暂存区已有方块：交换
		int t = hold_type;
		hold_type = piece.type;
		spawn(t, 0, board_w / 2);
	}

	hold_used = true;
	return true;
}
