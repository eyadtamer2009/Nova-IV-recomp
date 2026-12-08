#include "text_patches.h"
#include <hid/hid.h>
#include <kernel/heap.h>
#include <kernel/memory.h>
#include <os/logger.h>
#include <user/config.h>
#include <cstring>
#include <string>

// دالة تحويل النص من ترميز CP1256 (العربي) إلى UTF-8 عشان المحرك يفهمه
std::string ConvertToUTF8(const char* input) {
    if (!input) return "";
    std::string out = "";
    const unsigned char* p = (const unsigned char*)input;
    while (*p) {
        unsigned char c = *p++;
        if (c < 0x80) {
            out += (char)c;
        } else {
            uint16_t u = c;
            // التحقق من علامات الترقيم العربية
            if (c == 0xA1) u = 0x060C;      // فاصلة
            else if (c == 0xBA) u = 0x061B; // فاصلة منقوطة
            else if (c == 0xBF) u = 0x061F; // علامة استفهام
            // الحروف العربية الأساسية
            else if (c >= 0xC1 && c <= 0xD6) u = 0x0621 + (c - 0xC1);
            else if (c >= 0xD8 && c <= 0xDB) u = 0x0637 + (c - 0xD8);
            else if (c == 0xDC) u = 0x0640; // تطويل
            // الحروف العربية المتصلة والتشكيل
            else if (c >= 0xE1 && c <= 0xEA) u = 0x0641 + (c - 0xE1);
            else if (c >= 0xEB && c <= 0xF2) u = 0x064B + (c - 0xEB);
            // الحروف الفارسية / الإضافية
            else if (c == 0xF3) u = 0x0679;
            else if (c == 0xF4) u = 0x067E;
            else if (c == 0xF5) u = 0x0686;
            else if (c == 0xF6) u = 0x0688;
            else if (c == 0xF7) u = 0x0691;
            else if (c == 0xF8) u = 0x0698;
            else if (c == 0xF9) u = 0x06BA;
            else if (c == 0xFA) u = 0x06D2;

            // التحويل إلى UTF-8
            if (u < 0x800) {
                out += (char)(0xC0 | (u >> 6));
                out += (char)(0x80 | (u & 0x3F));
            } else {
                out += (char)(0xE0 | (u >> 12));
                out += (char)(0x80 | ((u >> 6) & 0x3F));
                out += (char)(0x80 | (u & 0x3F));
            }
        }
    }
    return out;
}

// Load text card.
PPC_FUNC_IMPL(__imp__sub_825ECB48);
PPC_FUNC_HOOK(sub_825ECB48)
{
    auto* pMessage = (const char*)(base + ctx.r5.u32);
    void* pNewMessage = nullptr;
    void* pConvertedMessage = nullptr;
    std::string utf8String;

    // 1. تطبيق التعديلات (Redirects) أولاً كما في الكود الأصلي
    for (auto& redirect : TextPatches::s_redirectedMessages)
    {
        if (HashStr(pMessage) != redirect.first)
            continue;

        pNewMessage = g_userHeap.Alloc(strlen(redirect.second) + 1);
        strcpy((char*)pNewMessage, redirect.second);
        ctx.r5.u32 = g_memory.MapVirtual(pNewMessage);
        pMessage = redirect.second; // تحديث المؤشر للنص الجديد
        break; // الخروج من الحلقة بعد إيجاد التطابق
    }

    // 2. تحويل النص إلى UTF-8 (دعم العربي)
    if (pMessage) {
        utf8String = ConvertToUTF8(pMessage);
        if (utf8String != pMessage) {
            pConvertedMessage = g_userHeap.Alloc(utf8String.length() + 1);
            strcpy((char*)pConvertedMessage, utf8String.c_str());
            ctx.r5.u32 = g_memory.MapVirtual(pConvertedMessage);
        }
    }

    // 3. استدعاء المحرك الأصلي
    __imp__sub_825ECB48(ctx, base);

    // 4. تنظيف الذاكرة بعد الانتهاء
    if (pConvertedMessage) {
        g_userHeap.Free(pConvertedMessage);
    }
    if (pNewMessage) {
        g_userHeap.Free(pNewMessage);
    }
}

// Load text book.
PPC_FUNC_IMPL(__imp__sub_821735B8);
PPC_FUNC_HOOK(sub_821735B8)
{
    auto* pTextBookPath = (const char*)(base + ctx.r5.u32);
    void* pNewTextBookPath = nullptr;

    if (Config::IsControllerIconsPS3())
    {
        static constexpr const char* MSG_HINT_PS3 = "text/msg_hint_ps3.mst";

        if (strcmp(pTextBookPath, "text/msg_hint_xenon.mst") == 0)
        {
            pNewTextBookPath = g_userHeap.Alloc(strlen(MSG_HINT_PS3) + 1);
            strcpy((char*)pNewTextBookPath, MSG_HINT_PS3);
            ctx.r5.u32 = g_memory.MapVirtual(pNewTextBookPath);
        }
    }

    __imp__sub_821735B8(ctx, base);

    if (!pNewTextBookPath)
        return;

    g_userHeap.Free(pNewTextBookPath);
}

// Sonicteam::GameImp::OpenHintWindow (speculatory)
PPC_FUNC_IMPL(__imp__sub_82173838);
PPC_FUNC_HOOK(sub_82173838)
{
    if (!Config::Hints)
    {
        auto pMessage = (const char*)(base + ctx.r4.u32);

        // Block specific hints from volumes.
        for (auto& pattern : TextPatches::s_hintPatterns)
        {
            if (strcmpWildcard(pMessage, pattern))
            {
                LOGFN_UTILITY("Blocked hint: {}", pMessage);
                return;
            }
        }
    }

    __imp__sub_82173838(ctx, base);
}
