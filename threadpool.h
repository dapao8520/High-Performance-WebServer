#ifndef THREADPOOL_H
#define THREADPOOL_H

#include <list>
#include <cstdio>
#include <exception>
#include <pthread.h>
#include "locker.h" // 引入我们刚才写的锁

// 模板类，T 代表订单任务的类型
template <typename T>
class threadpool {
public:
    // 默认招 8 个厨师，最多允许积压 10000 个订单
    threadpool(int thread_number = 8, int max_requests = 10000);
    ~threadpool();
    
    // 大堂经理向队列里添加订单的方法
    bool append(T *request);

private:
    // 厨师干活的循环函数 (必须是 static)
    static void *worker(void *arg);
    void run();

private:
    int m_thread_number;        // 厨师数量
    pthread_t *m_threads;       // 存放厨师(线程)ID的数组
    std::list<T *> m_workqueue; // 订单队列 (存放任务)
    locker m_queuelocker;       // 保护订单队列的互斥锁
    sem m_queuestat;            // 提醒厨师有订单的铃铛(信号量)
};

template <typename T>
threadpool<T>::threadpool(int thread_number, int max_requests) : 
        m_thread_number(thread_number), m_threads(NULL) {
    
    m_threads = new pthread_t[m_thread_number];

    // 循环招募厨师
    for (int i = 0; i < thread_number; ++i) {
        // 创建线程，让它去执行 worker 函数
        if (pthread_create(m_threads + i, NULL, worker, this) != 0) {
            delete[] m_threads;
            throw std::exception();
        }
        // 把线程分离，让它自己运行，主线程不管它死活了
        pthread_detach(m_threads[i]);
    }
}

template <typename T>
threadpool<T>::~threadpool() {
    delete[] m_threads;
}

// 经理往队列里扔订单
template <typename T>
bool threadpool<T>::append(T *request) {
    m_queuelocker.lock(); // 先锁住订单本
    m_workqueue.push_back(request); // 写入订单
    m_queuelocker.unlock(); // 解锁订单本
    
    m_queuestat.post(); // 摇铃铛！通知厨师起来干活！
    return true;
}

// 厨师干活的入口
template <typename T>
void *threadpool<T>::worker(void *arg) {
    threadpool *pool = (threadpool *)arg;
    pool->run();
    return pool;
}

// 厨师真正的抢单逻辑
template <typename T>
void threadpool<T>::run() {
    while (true) {
        m_queuestat.wait(); // 听见铃铛响才往下走，否则一直卡在这里睡觉

        m_queuelocker.lock(); // 冲过去抢订单本，上锁
        if (m_workqueue.empty()) {
            m_queuelocker.unlock();
            continue;
        }
        T *request = m_workqueue.front(); // 撕下第一页订单
        m_workqueue.pop_front();
        m_queuelocker.unlock(); // 解锁订单本，让别的厨师也能去拿后面的订单

        if (!request) continue;
        
        // 厨师开始炒菜！(调用任务类的 process 函数)
        request->process(); 
    }
}

#endif