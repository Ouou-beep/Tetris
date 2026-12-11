#pragma once

#include <vector>

// ==================== 游戏常量 ====================
const int board_w = 10;   // 棋盘列数
const int board_h = 20;   // 棋盘行数

// 当前正在操作的方块
// row/col 是方块包围盒左上角的坐标，rot 是旋转态（0~3）
struct Piece {
	int type=0;
	int row=0;
	int col=0;
	int rot=0;
};

// ============ 全局数据（定义在 tetris.cpp 中） ============
extern std::vector<std::vector<char>> board;                              // 棋盘：'*' 空，'#' 已锁定
extern std::vector<std::vector<std::vector<int>>> shape;                  // 7 种方块的基准形状
extern std::vector<std::vector<std::vector<std::vector<int>>>> rot_shape; // [类型][旋转态] 的格子偏移表
extern Piece piece;                                                       // 当前方块
extern int next_type;                                                     // 下一块的类型（HUD 预览用）
extern int hold_type;                                                     // 暂存区的方块类型（-1 表示空）

// ==================== 函数声明 ====================
void build_rotations();                            // 预计算所有方块的 4 个旋转态
bool in_block(int row, int col);                   // 判断某格是否属于当前方块（渲染用）
bool can_place(int row, int col);                  // 判断当前方块能否放在该位置
void lock();                                       // 把当前方块写入棋盘
bool try_rotate();                                 // 顺时针旋转（带墙踢）；返回是否成功
int hard_drop();                                   // 硬降：方块下移到底，返回下落格数
int clear_lines();                                 // 消除满行，返回消掉的行数
void draw_board(int score, int level, int lines);  // 画棋盘 + 右侧信息栏
void spawn(int type, int row, int col);            // 生成指定类型/位置的方块
void init_piece_source();                          // 初始化 7-bag 随机源
void spawn_next();                                 // 生成预览中的方块，并从袋中取新的下一块
bool try_hold();                                   // 暂存/交换当前方块；每个方块限用一次
