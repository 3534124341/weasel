Moonkit 输入法
==============

基于中州韵输入法引擎（Rime Input Method Engine）构建的独立定制版。

授权条款：GPLv3
项目主页：https://github.com/3534124341/moonkit-ime

安装与升级
----------

适用于 Windows 8.1 ~ Windows 11。

双击安装包即可新装或覆盖升级，不需要先手动卸载旧版。升级时安装程序会退出正在运行的 Moonkit 服务，备份旧安装目录中的 data，写入新版程序与默认配置，并把旧共享 Rime 目录中的 *.userdb 迁移到 Moonkit 用户目录。

安装不会删除官方小狼毫，也不会改动它的注册表项。

使用
----

在输入法列表中选择 Moonkit（月亮图标）即可输入简体中文。
候选词横向排列；候选菜单出现时，Up / Down 分别对应 Page_Up / Page_Down 翻页。
可通过 Ctrl+` 或 F4 呼出方案选单、切换输入方式。

定制
----

Moonkit 的用户配置和词库位于 `%APPDATA%\Rime\Moonkit`，与官方小狼毫隔离。
开始菜单的 Moonkit 文件夹提供用户文件夹和重新部署入口。
样式由安装包固定，语言栏默认显示“中/英/A”；右键点击语言栏按钮可显示或隐藏文字，隐藏不影响菜单入口；后续外观变化将通过独立皮肤方案提供。
修改词库或配置文件后，需要重新部署才能生效。

本项目不包含在线自动更新组件；需要升级时请直接运行新版安装包。

致谢
----

Moonkit 基于 Rime 及其开源组件构建，特别感谢以下项目与贡献者：

  * 【朙月拼音】系列及【八股文】词典
    - 部分数据来源于 CC-CEDICT、Android 拼音、新酷音、OpenCC 等开源项目
  * Rime Input Method Engine 及其社区贡献者
  * 图标与配色方案的原始设计者

本项目引用了以下开源软件：

  * Boost C++ Libraries (Boost Software License)
  * curl (MIT/X derivate license)
  * google-glog (BSD 3-Clause License)
  * Google Test (BSD 3-Clause License)
  * LevelDB (BSD 3-Clause License)
  * librime (BSD 3-Clause License)
  * marisa-trie (BSD 2-Clause License, LGPL 2.1)
  * OpenCC (Apache License 2.0)
  * plum (GNU Lesser General Public License v3.0)
  * yaml-cpp (MIT License)
  * 7-Zip (GNU LGPLv2.1+ with unRAR restriction)
