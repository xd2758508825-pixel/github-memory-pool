/*
  简易图书管理 GUI（C + GTK3）
  文件: gui_library.c
  功能：
  - 按书号维护索引表（线性表，升序）
  - 采编入库（新书或增加库存）
  - 借阅（登记借阅者证号与归还期限，减少现存量）
  - 归还（按书号+证号匹配借阅记录并注销，增加现存量）
  - 列表显示图书与借阅记录
  - 保存/加载（books.txt / borrows.txt，文本格式）
  编译（需要 GTK3 开发包）:
    gcc `pkg-config --cflags gtk+-3.0` -o gui_library gui_library.c `pkg-config --libs gtk+-3.0`
  运行：
    ./gui_library
*/

#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_BOOKS 1000
#define MAX_BORROWS 5000
#define TITLE_LEN 256
#define AUTHOR_LEN 128
#define CARDNO_LEN 64
#define DATE_LEN 64

typedef struct {
    int id;
    char title[TITLE_LEN];
    char author[AUTHOR_LEN];
    int stock;
    int total;
} Book;

typedef struct {
    int book_id;
    char cardno[CARDNO_LEN];
    char due_date[DATE_LEN];
} BorrowRecord;

/* 全局数据 */
static Book books[MAX_BOOKS];
static int bookCount = 0;
/* indexList 存储 books 数组下标，按 books[idx].id 升序排列 */
static int indexList[MAX_BOOKS];
static int indexCount = 0;

static BorrowRecord borrows[MAX_BORROWS];
static int borrowCount = 0;

/* GTK widgets we need to update/inspect */
typedef struct {
    GtkWidget *entry_add_id, *entry_add_title, *entry_add_author, *entry_add_qty;
    GtkWidget *entry_borrow_id, *entry_borrow_card, *entry_borrow_due;
    GtkWidget *entry_return_id, *entry_return_card;
    GtkWidget *tree_books, *tree_borrows;
    GtkListStore *store_books, *store_borrows;
} UIWidgets;

static UIWidgets ui;

/* 索引表操作：二分查找返回 indexList 的位置或插入点的负值-pos-1 */
static int index_bsearch(int bookId) {
    int low = 0, high = indexCount - 1;
    while (low <= high) {
        int mid = (low + high) / 2;
        int midBookId = books[indexList[mid]].id;
        if (midBookId == bookId) return mid;
        if (midBookId < bookId) low = mid + 1;
        else high = mid - 1;
    }
    return -(low) - 1;
}

/* 插入 books 下标 pos 到 indexList 并保持升序 */
static void index_insert(int pos) {
    int bookId = books[pos].id;
    int r = index_bsearch(bookId);
    if (r >= 0) return; /* 已存在 */
    int ins = -r - 1;
    for (int i = indexCount; i > ins; --i) indexList[i] = indexList[i - 1];
    indexList[ins] = pos;
    indexCount++;
}

/* 根据书号查找 books 数组下标，找不到返回 -1 */
static int find_book_by_id(int bookId) {
    int r = index_bsearch(bookId);
    if (r >= 0) return indexList[r];
    return -1;
}

/* 刷新书籍列表（TreeView） */
static void refresh_books_view() {
    gtk_list_store_clear(ui.store_books);
    for (int i = 0; i < indexCount; ++i) {
        Book *b = &books[indexList[i]];
        GtkTreeIter iter;
        gtk_list_store_append(ui.store_books, &iter);
        gtk_list_store_set(ui.store_books, &iter,
                           0, b->id,
                           1, b->stock,
                           2, b->total,
                           3, b->title,
                           4, b->author,
                           -1);
    }
}

/* 刷新借阅记录视图 */
static void refresh_borrows_view() {
    gtk_list_store_clear(ui.store_borrows);
    for (int i = 0; i < borrowCount; ++i) {
        GtkTreeIter iter;
        gtk_list_store_append(ui.store_borrows, &iter);
        gtk_list_store_set(ui.store_borrows, &iter,
                           0, borrows[i].book_id,
                           1, borrows[i].cardno,
                           2, borrows[i].due_date,
                           -1);
    }
}

/* 保存数据到文件 books.txt, borrows.txt */
static void save_data_to_files() {
    FILE *f = fopen("books.txt", "w");
    if (f) {
        fprintf(f, "%d\n", bookCount);
        for (int i = 0; i < bookCount; ++i) {
            Book *b = &books[i];
            /* 使用制表符分隔，避免换行 */
            fprintf(f, "%d\t%s\t%s\t%d\t%d\n", b->id, b->title, b->author, b->stock, b->total);
        }
        fclose(f);
    } else {
        GtkWidget *d = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_OK,
                                              "保存 books.txt 失败");
        gtk_dialog_run(GTK_DIALOG(d));
        gtk_widget_destroy(d);
    }

    f = fopen("borrows.txt", "w");
    if (f) {
        fprintf(f, "%d\n", borrowCount);
        for (int i = 0; i < borrowCount; ++i) {
            fprintf(f, "%d\t%s\t%s\n", borrows[i].book_id, borrows[i].cardno, borrows[i].due_date);
        }
        fclose(f);
    } else {
        GtkWidget *d = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_OK,
                                              "保存 borrows.txt 失败");
        gtk_dialog_run(GTK_DIALOG(d));
        gtk_widget_destroy(d);
    }
}

/* 从文件加载数据（若文件不存在则忽略） */
static void load_data_from_files() {
    FILE *f = fopen("books.txt", "r");
    if (!f) return;
    if (fscanf(f, "%d\n", &bookCount) != 1) { fclose(f); bookCount = 0; return; }
    if (bookCount > MAX_BOOKS) bookCount = MAX_BOOKS;
    char line[1024];
    for (int i = 0; i < bookCount; ++i) {
        if (!fgets(line, sizeof(line), f)) { bookCount = i; break; }
        // 格式: id\t title\t author\t stock\t total\n
        char *p = line;
        char *tok = strtok(p, "\t");
        int id = tok ? atoi(tok) : 0;
        tok = strtok(NULL, "\t"); char title[TITLE_LEN] = ""; if (tok) { strncpy(title, tok, TITLE_LEN); title[strcspn(title, "\n")] = 0; }
        tok = strtok(NULL, "\t"); char author[AUTHOR_LEN] = ""; if (tok) { strncpy(author, tok, AUTHOR_LEN); author[strcspn(author, "\n")] = 0; }
        tok = strtok(NULL, "\t"); int stock = tok ? atoi(tok) : 0;
        tok = strtok(NULL, "\t"); int total = tok ? atoi(tok) : stock;
        books[i].id = id;
        strncpy(books[i].title, title, TITLE_LEN);
        strncpy(books[i].author, author, AUTHOR_LEN);
        books[i].stock = stock;
        books[i].total = total;
    }
    fclose(f);
    /* rebuild indexList */
    indexCount = 0;
    for (int i = 0; i < bookCount; ++i) index_insert(i);

    f = fopen("borrows.txt", "r");
    if (!f) return;
    if (fscanf(f, "%d\n", &borrowCount) != 1) { fclose(f); borrowCount = 0; return; }
    if (borrowCount > MAX_BORROWS) borrowCount = MAX_BORROWS;
    for (int i = 0; i < borrowCount; ++i) {
        if (!fgets(line, sizeof(line), f)) { borrowCount = i; break; }
        char *p = line;
        char *tok = strtok(p, "\t");
        int id = tok ? atoi(tok) : 0;
        tok = strtok(NULL, "\t"); char card[CARDNO_LEN] = ""; if (tok) { strncpy(card, tok, CARDNO_LEN); card[strcspn(card, "\n")] = 0; }
        tok = strtok(NULL, "\t"); char due[DATE_LEN] = ""; if (tok) { strncpy(due, tok, DATE_LEN); due[strcspn(due, "\n")] = 0; }
        borrows[i].book_id = id;
        strncpy(borrows[i].cardno, card, CARDNO_LEN);
        strncpy(borrows[i].due_date, due, DATE_LEN);
    }
    fclose(f);
}

/* 回调：入库按钮 */
static void on_add_book_clicked(GtkButton *btn, gpointer user_data) {
    const char *id_text = gtk_entry_get_text(GTK_ENTRY(ui.entry_add_id));
    const char *title = gtk_entry_get_text(GTK_ENTRY(ui.entry_add_title));
    const char *author = gtk_entry_get_text(GTK_ENTRY(ui.entry_add_author));
    const char *qty_text = gtk_entry_get_text(GTK_ENTRY(ui.entry_add_qty));

    if (!id_text || strlen(id_text) == 0) {
        GtkWidget *d = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING, GTK_BUTTONS_OK, "请输入书号（整数）。");
        gtk_dialog_run(GTK_DIALOG(d)); gtk_widget_destroy(d); return;
    }
    if (!title || strlen(title) == 0) {
        GtkWidget *d = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING, GTK_BUTTONS_OK, "请输入书名。");
        gtk_dialog_run(GTK_DIALOG(d)); gtk_widget_destroy(d); return;
    }
    int id = atoi(id_text);
    if (id == 0 && strcmp(id_text, "0") != 0) {
        GtkWidget *d = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING, GTK_BUTTONS_OK, "书号必须为整数。");
        gtk_dialog_run(GTK_DIALOG(d)); gtk_widget_destroy(d); return;
    }
    int qty = atoi(qty_text);
    if (qty <= 0) {
        GtkWidget *d = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING, GTK_BUTTONS_OK, "数量请输入正整数。");
        gtk_dialog_run(GTK_DIALOG(d)); gtk_widget_destroy(d); return;
    }

    int pos = find_book_by_id(id);
    if (pos >= 0) {
        books[pos].total += qty;
        books[pos].stock += qty;
        GtkWidget *d = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_OK,
                                              "书号已存在，库存已增加。");
        gtk_dialog_run(EIFinished making tool call. I need to output now.