#include <iostream>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <string.h>
#include <sys/epoll.h>
#include <fcntl.h>
#include "threadpool.h" // 引入我们刚才写的线程池
#include "sql_connection_pool.h" // ✨ 引入连接池

// ================= 新增：定义任务类 (一单菜) =================
class Task {
public:
    int sockfd;
    connection_pool* m_connPool; // ✨ 新增：任务必须知道去哪个池子拿连接

    // ✨ 修改构造函数：把池子传进来
    Task(int fd, connection_pool* pool) : sockfd(fd), m_connPool(pool) {}
    
   // 厨师真正炒菜的地方 (子线程里执行)
    void process() {
        char buffer[2048] = {0};
        int len = recv(sockfd, buffer, sizeof(buffer)-1, 0);
        
        if (len <= 0) {
            close(sockfd);
            return;
        } 
        
        std::cout << "========== Browser Request ==========\n" << buffer << "=====================================\n";

        std::string request(buffer);
        size_t pos = request.find("\r\n");
        if (pos == std::string::npos) { close(sockfd); return; }
        
        std::string request_line = request.substr(0, pos);
        std::string response; // 准备回发给客人的报文

        // ================= 路线 A：客人索要登录页面 (GET) =================
        if (request_line.find("GET / HTTP") != std::string::npos || request_line.find("GET /login HTTP") != std::string::npos) {
            // 这是一段带有 form 表单的 HTML，action="/login" 意味着点击登录会向 /login 发送 POST 请求
            std::string html = 
                "<html><head><title>登录系统</title><meta charset='utf-8'></head>"
                "<body style='text-align:center; margin-top:100px; font-family: 微软雅黑;'>"
                "<h2>🔥 C++ 高并发 WebServer 登录验证 🔥</h2>"
                "<form action='/login' method='POST'>"
                "账号: <input type='text' name='user'><br><br>"
                "密码: <input type='password' name='password'><br><br>"
                "<input type='submit' value='立即登录' style='padding:5px 20px;'>"
                "</form></body></html>";

            response = "HTTP/1.1 200 OK\r\nContent-Type: text/html;charset=utf-8\r\nConnection: close\r\n\r\n" + html;
        } 
        // ================= 路线 B：客人提交了账号密码 (POST) =================
        else if (request_line.find("POST /login") != std::string::npos) {
            // 1. 找空行 (\r\n\r\n)，空行后面的全是客人的输入数据 (Body)
            size_t body_pos = request.find("\r\n\r\n");
            std::string login_msg = "<h3 style='color:red;'>解析失败或数据库异常！</h3>";

            if (body_pos != std::string::npos) {
                // 截取 Body 内容，长这样：user=admin&password=123456
                std::string body = request.substr(body_pos + 4);
                std::cout << "[FSM] 提取到 POST Body: " << body << std::endl;

                // 2. 暴力字符串切割：抠出账号和密码 (面试写项目可以先这样简写)
                std::string req_user = "", req_pwd = "";
                size_t and_pos = body.find("&");
                if (and_pos != std::string::npos) {
                    std::string user_part = body.substr(0, and_pos); // user=admin
                    std::string pwd_part = body.substr(and_pos + 1); // password=123456
                    
                    req_user = user_part.substr(user_part.find("=") + 1);
                    req_pwd = pwd_part.substr(pwd_part.find("=") + 1);
                }

                // 3. 真正去数据库里验明正身！
                if (!req_user.empty() && !req_pwd.empty()) {
                    MYSQL *mysql = NULL;
                    connectionRAII mysqlcon(&mysql, m_connPool); 
                    
                    if (mysql) {
                        // ✨ 动态拼接 SQL 语句！(注意单引号)
                        std::string sql = "SELECT passwd FROM user WHERE username='" + req_user + "'";
                        
                        if (mysql_query(mysql, sql.c_str()) == 0) {
                            MYSQL_RES *res = mysql_store_result(mysql); 
                            if (res) {
                                MYSQL_ROW row = mysql_fetch_row(res); 
                                if (row) {
                                    std::string db_passwd = row[0]; 
                                    if (db_passwd == req_pwd) {
                                        login_msg = "<h2 style='color:green;'>🎉 登录成功！欢迎尊贵的 " + req_user + " !</h2>";
                                    } else {
                                        login_msg = "<h2 style='color:red;'>❌ 密码错误，请重试！</h2>";
                                    }
                                } else {
                                    login_msg = "<h2 style='color:red;'>❌ 查无此人！账号不存在！</h2>";
                                }
                                mysql_free_result(res); 
                            }
                        }
                    }
                }
            }

            // 把验证结果返回给浏览器
            std::string html = 
                "<html><body style='text-align:center; margin-top:100px; font-family: 微软雅黑;'>"
                + login_msg + "<br><a href='/'>返回重新登录</a></body></html>";
            response = "HTTP/1.1 200 OK\r\nContent-Type: text/html;charset=utf-8\r\nConnection: close\r\n\r\n" + html;
        }
        // ================= 路线 C：客人瞎搞请求 =================
        else {
            std::string html = "<html><body style='text-align:center;'><h2>404 Not Found</h2><p>你在找什么呢？</p></body></html>";
            response = "HTTP/1.1 404 Not Found\r\nContent-Type: text/html;charset=utf-8\r\nConnection: close\r\n\r\n" + html;
        }

        // 统一把准备好的响应报文发回去
        send(sockfd, response.c_str(), response.length(), 0);
        close(sockfd); 
    }
};
// ==============================================================

int setnonblocking(int fd) {
    int old_option = fcntl(fd, F_GETFL);
    fcntl(fd, F_SETFL, old_option | O_NONBLOCK);
    return old_option;
}

int main() {
    // 1. 初始化大饭店网络
    int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(8080);
    
    int reuse = 1;
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    bind(listen_fd, (struct sockaddr*)&address, sizeof(address));
    listen(listen_fd, 5);


// ✨ 1. 初始化数据库连接池 (单例模式)
    connection_pool *connPool = connection_pool::GetInstance();
    
    // 初始化参数：地址, 账号, 密码, 库名, 端口, 最大连接数
    // ⚠️ 注意：这里的 "root" 和 "123456" 必须换成你 Linux 里真实的 MySQL 账号密码！
    // 如果你刚才 sudo mysql 直接进了没有密码，这里密码就填空字符串 ""
    connPool->init("localhost", "root", "", "webserverdb", 3306, 8);
    
    std::cout << "MySQL Pool initialized!" << std::endl;


    // 2. 雇佣大堂经理 (Epoll)
    int epoll_fd = epoll_create(5);
    epoll_event events[10000];
    epoll_event event;
    event.data.fd = listen_fd;
    event.events = EPOLLIN;
    epoll_ctl(epoll_fd, EPOLL_CTL_ADD, listen_fd, &event);

    // 3. ✨✨✨ 招募后厨团队 (创建线程池) ✨✨✨
    threadpool<Task>* pool = new threadpool<Task>(8, 10000); // 招 8 个厨师
    std::cout << "ThreadPool & Epoll Server started!" << std::endl;

    // 4. 大堂经理开始工作
    while (true) {
        int number = epoll_wait(epoll_fd, events, 10000, -1);
        
        for (int i = 0; i < number; i++) {
            int sockfd = events[i].data.fd;

            if (sockfd == listen_fd) {
                // 有新客人，分配座位
                struct sockaddr_in client_address;
                socklen_t client_len = sizeof(client_address);
                int conn_fd = accept(listen_fd, (struct sockaddr*)&client_address, &client_len);
                
                event.data.fd = conn_fd;
                event.events = EPOLLIN | EPOLLET; // 依然是 ET 模式
                setnonblocking(conn_fd);
                epoll_ctl(epoll_fd, EPOLL_CTL_ADD, conn_fd, &event);
                std::cout << "New client: " << conn_fd << std::endl;
            }
            else if (events[i].events & EPOLLIN) {
                // ✨ 修改：派单时，连同数据库池子一起扔给厨师
                Task* task = new Task(sockfd, connPool);
                pool->append(task); 
            }
        }
    }
    
    close(listen_fd);
    close(epoll_fd);
    return 0;
}