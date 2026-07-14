# 图片合成工具 (image-composer)

原生 Windows GUI 工具：将多张图片按横向或纵向合成一张，可配置间距与背景色。

**网页介绍：** https://cuishaoyang.com/image-composer  
**本仓库：** https://github.com/Cuishaoyang99/image-composer

## 功能

- 多图横向 / 纵向拼接
- 间距与背景色设置
- 基于系统 WIC 解码常见图片格式

## 技术栈

- C++17
- Win32 API
- Windows Imaging Component (WIC)
- CMake / MSVC

## 编译

```bat
build.bat
```

或进入 `native/` 使用 CMake 配置后编译。运行可使用 `run.bat`。

## 环境

- Windows 10 / 11
- Visual Studio 2022（含 C++ 工具链）

## 免责声明

开源学习用途，按原样提供。
