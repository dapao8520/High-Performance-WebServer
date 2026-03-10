# 🚀 High-Performance C++ WebServer

基于 C++11 实现的轻量级、高性能并发 Web 服务器。本项目旨在深入理解 Linux 网络编程与高并发架构，从零手写实现了一个基于 **半同步/半反应堆 (Half-Sync/Half-Reactor)** 模式的工业级 Web 服务器核心引擎。

## 💡 核心技术栈

* **网络模型**：采用 `Epoll` 边缘触发 (ET 模式) + 非阻塞 I/O，极大降低了无效的就绪通知，突破传统 Select/Poll 的性能瓶颈，显著提升 I/O 吞吐量。
* **并发架构**：基于 `Reactor` 事件处理模式。主线程（Epoll）负责全速监听和接收网络连接，工作线程池（`std::vector<pthread_t>`）负责异步处理业务逻辑，实现网络接收与业务计算的完美解耦。
* **HTTP 状态机**：通过主从有限状态机 (FSM) 完美解析 HTTP 报文。支持无缝解析 `GET` 与 `POST` 请求，实现请求行、请求头和 Request Body 的精准切割与参数提取。
* **数据库连接池**：采用局部静态变量实现线程安全的懒汉式单例模式，提前预分配 MySQL 物理连接（专线）。结合 **RAII 机制**（资源获取即初始化），彻底杜绝了高并发环境下的数据库连接泄漏与死锁问题。
* **多线程同步**：底层封装互斥锁 (`locker`) 与信号量 (`sem`) 实现经典的生产者-消费者模型，保障线程池任务队列的绝对线程安全，避免多线程竞态条件。

## ⚙️ 环境配置

* **操作系统**：Linux (Ubuntu / WSL)
* **编译器**：g++ (完全支持 C++11 特性)
* **数据库**：MySQL (通过 MySQL C API 交互)
* **压测工具**：Webbench 1.5

## 🚀 编译与运行指南

**1. 安装必要的 MySQL 客户端依赖库：**
```bash
sudo apt-get update
sudo apt-get install libmysqlclient-dev -y
```

**2. 编译项目：**
```bash
g++ main.cpp -o server -pthread -lmysqlclient
```

**3. 配置本地 MySQL 数据库：**
请进入 MySQL 命令行，依次执行以下 SQL 语句建立测试库与用户表：
```sql
CREATE DATABASE webserverdb;
USE webserverdb;
CREATE TABLE user(
    username char(50) NULL,
    passwd char(50) NULL
)ENGINE=InnoDB;
-- 插入测试账号
INSERT INTO user(username, passwd) VALUES('admin', '123456');
```

**4. 启动服务器：**
*(注：为适配 Ubuntu 下 MySQL 默认的 auth_socket 认证机制，需使用 sudo 提权运行以获取本地 root 通道)*
```bash
sudo ./server
```

**5. 浏览器访问测试：**
打开任意浏览器，访问 `http://127.0.0.1:8080/`，即可看到动态交互的 Web 登录页面。

## 📈 终极压力测试 (Webbench)

在极高并发的压测环境下，本服务器引擎展现出了强大的抗压能力与极其稳定的吞吐性能。

* **测试条件**：1000 个并发客户端 (Clients)，持续无间断轰炸 5 秒。
* **测试指令**：`webbench -c 1000 -t 5 http://127.0.0.1:8080/`

**🏆 核心跑分数据**：
* **QPS (每秒查询率)**: **17,553 QPS** (等效于 1,053,204 pages/min)
* **错误率**: **0%** (0 failed)

![压测结果截图](./test_result.png)

![动态登录截图](./login_success.png)

## 📝 项目总结
通过本项目的全链路独立开发与不断试错（解决端口占用、RAII连接池泄漏、WSL鉴权暗坑等），深度夯实了 Linux 操作系统底层调用、C++ 内存与多线程管理，以及 HTTP/TCP 协议族的核心原理，具备了构建工业级 C++ 后端服务的基础能力。