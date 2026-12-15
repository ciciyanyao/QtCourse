TEMPLATE = subdirs
CONFIG += ordered

# 三个子工程共用 common/ 下的协议层与 assets/ 下的样式资源
SUBDIRS = chatserver chatclient chatdemo
