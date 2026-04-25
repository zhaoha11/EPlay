#pragma once
#include"Function.h"
#include<memory.h>
#include <sys/types.h>
#include<sys/socket.h>
#include<sys/stat.h>
#include<fcntl.h>
#include <cerrno>
#include <signal.h>
#include <cstdio>
#include <stdlib.h>
#include<unistd.h>

class CProcess
{
public:
    CProcess() {
        m_func = NULL;
    }
    ~CProcess() {
        if (m_func) {
            delete m_func;
            m_func = NULL;
        }
    }
    template<class F, class... Args>
    //将要创建的进程函数包装成一个封装Function对象,
    int SetEntryFunction(F&& f, Args&&... args)
    {
        delete m_func;
        m_func = new CFunction<F, Args...>(std::forward<F>(f),
            std::forward<Args>(args)...); // CTAD
        return 0;
    }

    int CreateProcess() {
        if (m_func == NULL)return -1;
        int ret = socketpair(AF_LOCAL, SOCK_STREAM, 0, pipes);
        if (ret == -1)return -2;

        pid_t pid = fork();
        if (pid == -1)return -3;
        if (pid == 0) {
            //子进程
            close(pipes[1]);
            pipes[1] = 0;
            ret = (*m_func)();
            exit(0);
        }
        //主进程
        close(pipes[0]);
        pipes[0] = 0;
        m_pid = pid;
        return 0;
    }
    //进程间通信方式
    int SendFD(int fd) {//主进程完成
        struct msghdr msg;
        iovec iov[2];
        char buf[2][10] = { "edoyun","jueding" };
        iov[0].iov_base = buf[0];
        iov[0].iov_len = sizeof(buf[0]);
        iov[1].iov_base = buf[1];
        iov[1].iov_len = sizeof(buf[1]);
        msg.msg_iov = iov;
        msg.msg_iovlen = 2;

        // 下面的数据，才是我们需要传递的。
        cmsghdr* cmsg = (cmsghdr*)calloc(1, CMSG_LEN(sizeof(int)));
        if (cmsg == NULL)return -1;
        cmsg->cmsg_len = CMSG_LEN(sizeof(int));
        cmsg->cmsg_level = SOL_SOCKET;
        cmsg->cmsg_type = SCM_RIGHTS;
        *(int*)CMSG_DATA(cmsg) = fd;
        msg.msg_control = cmsg;
        msg.msg_controllen = cmsg->cmsg_len;

        ssize_t ret = sendmsg(pipes[1], &msg, 0);
        free(cmsg);
        if (ret == -1) {
            return -2;
        }
        return 0;
    }

    int RecvFD(int& fd)
    {
        msghdr msg;
        iovec iov[2];
        char buf[][10] = { "","" };
        iov[0].iov_base = buf[0];
        iov[0].iov_len = sizeof(buf[0]);
        iov[1].iov_base = buf[1];
        iov[1].iov_len = sizeof(buf[1]);
        msg.msg_iov = iov;
        msg.msg_iovlen = 2;

        cmsghdr* cmsg = (cmsghdr*)calloc(1, CMSG_LEN(sizeof(int)));
        if (cmsg == NULL)return -1;
        cmsg->cmsg_len = CMSG_LEN(sizeof(int));
        cmsg->cmsg_level = SOL_SOCKET;
        cmsg->cmsg_type = SCM_RIGHTS;
        msg.msg_control = cmsg;
        msg.msg_controllen = CMSG_LEN(sizeof(int));
        ssize_t ret = recvmsg(pipes[0], &msg, 0);
        if (ret == -1) {
            free(cmsg);
            return -2;
        }
        fd = *(int*)CMSG_DATA(cmsg);
        free(cmsg);
        return 0;
    }
    int SendSocket(int fd, const sockaddr_in* addrin) {
        struct msghdr msg;
        struct iovec iov;
        // 填充普通数据（示例数据，可按需修改）
        char buf[20];
        memcpy(buf, addrin, sizeof(sockaddr_in));
        iov.iov_base = buf;
        iov.iov_len = sizeof(buf);        
        // 初始化 msghdr
        memset(&msg, 0, sizeof(msg));
        msg.msg_iov = &iov;
        msg.msg_iovlen = 1;
        // 分配并填充控制消息（用于传递文件描述符）
        struct cmsghdr* cmsg = (cmsghdr*)calloc(1, CMSG_LEN(sizeof(int)));
        if (cmsg == NULL)return-1;
        cmsg->cmsg_len = CMSG_LEN(sizeof(int));
        cmsg->cmsg_level = SOL_SOCKET;
        cmsg->cmsg_type = SCM_RIGHTS;
        *(int*)CMSG_DATA(cmsg) = fd;// 将文件描述符放入控制消息数据部分
        msg.msg_control = cmsg;
        msg.msg_controllen = cmsg->cmsg_len;
        // 发送消息
        ssize_t ret = sendmsg(pipes[1], &msg, 0);
        free(cmsg);
        if (ret == -1) {
            return -2;
        }
        return 0;
    }
    int RecvSocket(int& fd,sockaddr_in* addrin) {
        msghdr msg;
        iovec iov;
        char buf[20] = "";
        iov.iov_base = buf;
        iov.iov_len =sizeof(buf);
       
        memset(&msg, 0, sizeof(msg));
        msg.msg_iov = &iov;
        msg.msg_iovlen = 1;
        cmsghdr* cmsg = (cmsghdr*)calloc(1, CMSG_LEN(sizeof(int)));
        if (cmsg == NULL)return-1;
        cmsg->cmsg_len = CMSG_LEN(sizeof(int));
        cmsg->cmsg_level = SOL_SOCKET;
        cmsg->cmsg_type = SCM_RIGHTS;
        msg.msg_control = cmsg;
        msg.msg_controllen = cmsg->cmsg_len;
        ssize_t ret = recvmsg(pipes[0], &msg, 0);
        if (ret == -1) {
            free(cmsg);
            return -2;
        }
        memcpy(addrin, buf, sizeof(sockaddr_in));
        fd = *(int*)CMSG_DATA(cmsg);// 从控制消息数据部分提取文件描述符
        free(cmsg);
        return 0;

    }
    static int SwitchDeamon() {
        pid_t ret = fork();
        if (ret == -1) return -1;
        if (ret > 0) exit(0); // 主进程到此为止

        // 子进程内容如下
        ret = setsid();
        if (ret == -1) return -2; // 失败，则返回

        ret = fork();
        if (ret == -1) return -3;
        if (ret > 0) exit(0); // 子进程到此为止

        // 孙进程的内容如下，进入守护状态
        for (int i = 0; i < 3; i++) close(i); //关闭标准输入（0）、标准输出（1）、标准错误（2）
        umask(0);
        signal(SIGCHLD, SIG_IGN);

        return 0;
    }
private:
    CFunctionBase* m_func;
    pid_t m_pid;
    int pipes[2];
};