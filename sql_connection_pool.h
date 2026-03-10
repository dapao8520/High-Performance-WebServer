#ifndef _CONNECTION_POOL_
#define _CONNECTION_POOL_

#include <stdio.h>
#include <list>
#include <mysql/mysql.h> // 必须安装 libmysqlclient-dev 才能引入
#include <string>
#include "locker.h"      // 复用我们之前的锁

class connection_pool {
public:
    // 局部静态变量实现的单例模式 (面试必考：懒汉模式，线程安全)
    static connection_pool *GetInstance() {
        static connection_pool connPool;
        return &connPool;
    }

    // 初始化数据库池
    void init(std::string url, std::string User, std::string PassWord, std::string DataBaseName, int Port, int MaxConn) {
        for (int i = 0; i < MaxConn; i++) {
            MYSQL *con = NULL;
            con = mysql_init(con);
            // 连接真实的 MySQL
            con = mysql_real_connect(con, url.c_str(), User.c_str(), PassWord.c_str(), DataBaseName.c_str(), Port, NULL, 0);
            
            if (con == NULL) {
                printf("MySQL Error\n");
                exit(1);
            }
            connList.push_back(con);
            ++m_FreeConn;
        }
        // 把铃铛的数值设置为连接的数量
        reserve = sem(m_FreeConn);
    }

    // 厨师来取一个连接
    MYSQL *GetConnection() {
        MYSQL *con = NULL;
        if (0 == connList.size()) return NULL;

        reserve.wait(); // 等铃铛 (如果没有空闲连接，厨师就会卡在这里等)
        lock.lock();    // 上锁，准备拿连接

        con = connList.front();
        connList.pop_front();

        lock.unlock();  // 解锁
        return con;
    }

    // 厨师用完了，把连接还回来
    bool ReleaseConnection(MYSQL *con) {
        if (NULL == con) return false;

        lock.lock();
        connList.push_back(con);
        lock.unlock();

        reserve.post(); // 摇铃铛，告诉别的厨师“有空闲连接啦！”
        return true;
    }

private:
    connection_pool() { m_FreeConn = 0; }
    ~connection_pool() {}

    int m_FreeConn;             // 当前空闲的连接数
    std::list<MYSQL *> connList; // 连接池本体 (链表)
    locker lock;                // 互斥锁
    sem reserve;                // 信号量
};

// ✨ 面试核弹：RAII 机制封装连接获取与释放 ✨
// 资源获取即初始化。不用担心厨师用完连接忘记还！
// ✨ 面试核弹：RAII 机制封装连接获取与释放 ✨
class connectionRAII {
public:
    connectionRAII(MYSQL **con, connection_pool *connPool) {
        *con = connPool->GetConnection();
        
        // ✨✨✨ 补上这一行！让小助手把借到的连接存进自己的口袋里 ✨✨✨
        conRAII = *con; 
        
        poolRAII = connPool;
    }
    
    ~connectionRAII() {
        poolRAII->ReleaseConnection(conRAII); // 这样才能把正确的连接还回去！
    }
private:
    MYSQL *conRAII;
    connection_pool *poolRAII;
};

#endif