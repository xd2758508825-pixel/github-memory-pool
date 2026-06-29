# GUI 图书管理系统（C + GTK3）

此目录包含一个使用 GTK3 的 C 语言实现的简易图书管理系统（图形界面）。功能与说明：

- 按书号维护索引表（线性表）以加速查找
- 采编入库（新书或增加库存）
- 借阅（登记借阅者证号与归还期限，减少现存量）
- 归还（按书号+证号匹配借阅记录并注销，增加现存量）
- 列表显示图书与借阅记录
- 保存/加载（books.txt / borrows.txt，文本格式）

构建要求

- 需要 GTK3 开发库（例如在 Debian/Ubuntu 上：

  sudo apt update
  sudo apt install build-essential libgtk-3-dev pkg-config

）

构建与运行

1. 编译：

   gcc `pkg-config --cflags gtk+-3.0` -o gui_library gui_library.c `pkg-config --libs gtk+-3.0`

2. 运行：

   ./gui_library

3. 数据文件

- 程序在当前工作目录下读写 books.txt 和 borrows.txt，用于持久化数据。

如何获取压缩包

我已把本目录的文件推送到仓库的 gui-library-c-gtk3 分支。你可以直接下载该分支的 ZIP：

https://github.com/xd2758508825-pixel/github-memory-pool/archive/refs/heads/gui-library-c-gtk3.zip

或在本地通过 git 克隆后打包：

git clone https://github.com/xd2758508825-pixel/github-memory-pool.git
cd github-memory-pool
git checkout gui-library-c-gtk3
zip -r gui-library-c-gtk3.zip gui-library-c-gtk3/
