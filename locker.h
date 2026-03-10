#ifndef LOCKER_H
#define LOCKER_H

#include <exception>
#include <pthread.h>
#include <semaphore.h>

// 1. 信号量 (相当于挂在后厨的铃铛)
// 铃铛响几下，就代表有几个订单。厨师听见铃声才干活，没铃声就睡觉。
// 1. 信号量 (相当于挂在后厨的铃铛)
class sem {
public:
    // ✨ 第 1 个：无参构造函数 (必须保留！为了让 connection_pool 能顺利创建默认的 reserve 对象)
    sem() {
        if (sem_init(&m_sem, 0, 0) != 0) throw std::exception();
    }

    // ✨ 第 2 个：带参数的构造函数 (为了后面能指定铃铛的初始数量)
    sem(int num) {
        if (sem_init(&m_sem, 0, num) != 0) throw std::exception();
    }

    ~sem() { sem_destroy(&m_sem); }
    
    // 等待铃响 (抢到一个订单，订单数 -1)
    bool wait() { return sem_wait(&m_sem) == 0; }
    // 摇铃铛 (来了一个新订单，订单数 +1)
    bool post() { return sem_post(&m_sem) == 0; }
private:
    sem_t m_sem;
};

// 2. 互斥锁 (相当于后厨订单本的保护罩)
// 一个厨师看订单本的时候，罩住不让别人看。
class locker {
public:
    locker() {
        if (pthread_mutex_init(&m_mutex, NULL) != 0) throw std::exception();
    }
    ~locker() { pthread_mutex_destroy(&m_mutex); }
    
    // 上锁
    bool lock() { return pthread_mutex_lock(&m_mutex) == 0; }
    // 解锁
    bool unlock() { return pthread_mutex_unlock(&m_mutex) == 0; }
private:
    pthread_mutex_t m_mutex;
};

#endif