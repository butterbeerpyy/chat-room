#include "./msg_queue.hh"
// 包含所需的标准库头文件
#include <mutex>
#include <condition_variable>
#include <string>
#include <queue>
#include <utility> // 包含 std::move

MSGQueue::MSGQueue() {}

MSGQueue::~MSGQueue() {}

// push a ``msg'' to the msg queue
// we assume that the msg queue has no capacity limit
void MSGQueue::push_msg(const std::string &msg) {
    // 1. 锁定互斥锁，保护共享队列
    // std::lock_guard 自动管理加锁和解锁，确保线程安全。
    std::lock_guard<std::mutex> lock(_mtx); 

    // 2. 将消息推入队列
    _msg_queue.push(msg);

    // 3. 通知：唤醒一个等待中的消费者线程（通过 _condition 变量）
    _condition.notify_one(); 
}

// pop a msg in the front of msg queue if it is not empty
// return a std::string variable representing the msg
std::string MSGQueue::pop_msg() {
    // 1. 锁定互斥锁，使用 std::unique_lock 配合条件变量
    // unique_lock 允许在等待时释放锁
    std::unique_lock<std::mutex> lock(_mtx);

    // 2. 阻塞等待：直到队列不为空
    // wait 函数会原子性地释放锁并阻塞线程。
    // 当被唤醒时，它会重新获取锁并检查 lambda 表达式 (谓词)。
    _condition.wait(lock, [this] {
        // 只有当 _msg_queue 不为空时，才允许线程继续执行。
        return !_msg_queue.empty();
    });

    // 3. 取出并移除队首消息
    // 使用 std::move 提升从队列元素到返回值的拷贝效率
    std::string msg = std::move(_msg_queue.front());
    _msg_queue.pop();
    
    // 4. 锁在 unique_lock 离开作用域时自动释放

    return msg;
}