#!/bin/sh
# 简单构建脚本：
# 需要安装 gtk+-3.0 开发包

gcc `pkg-config --cflags gtk+-3.0` -o gui_library gui_library.c `pkg-config --libs gtk+-3.0`

if [ $? -eq 0 ]; then
  echo "构建成功：./gui_library"
else
  echo "构建失败"
fi
