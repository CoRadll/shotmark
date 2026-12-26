#include "shotmark/core/hotkey.hpp"

#include <cctype>

namespace shotmark::core 
{
// TODO: parseHotkey / formatHotkey 由你实现。
    namespace
    {
        void trim(std::string& str)
        {
            std::string s;
            for(auto& c : str)
                if(!std::isspace(static_cast<unsigned char>(c)))
                    s = s + c;
            str = s;
        }
    }

    std::optional<Hotkey> parseHotkey(std::string_view str)
    {
        unsigned kMod = 0;
        unsigned kModRaw = 0;
        unsigned VK = 0;
        int segmentIndex = 1;
        std::string text{str};
        trim(text);
        for(char& c : text)
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        size_t begin = 0;
        size_t pos = 0;
        std::string seg = "";
        while(true)
        {
            pos = text.find('+', begin);
            if(pos == std::string_view::npos && segmentIndex == 1)
                return std::nullopt;
            if(pos != std::string_view::npos && segmentIndex >= 3)
                return std::nullopt;

            seg = (pos == std::string_view::npos ? text.substr(begin) : text.substr(begin, pos - begin));  
            if(pos != std::string_view::npos)
            {
                if(seg == "CTRL")
                    kModRaw = kModCtrl;
                else if(seg == "ALT")
                    kModRaw = kModAlt;
                else if(seg == "SHIFT")
                    kModRaw = kModShift;
                else if(seg == "WIN")
                    kModRaw = kModWin;
                else
                    return std::nullopt;
                if((kModRaw & kMod) != 0)
                    return std::nullopt;
                else
                    kMod = kMod | kModRaw;
            }
            else
            {
                if(seg.size() == 1)
                {
                    char c = seg[0];
                    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) 
                    {
                        VK = static_cast<unsigned char>(c);
                        return Hotkey{kMod, VK};
                    }
                    return std::nullopt;
                    // 如果不return，非法单字符会落到循环底部（pos == npos，begin = pos + 1
                    // 回绕成 0），下一轮由 segmentIndex >= 3 拦下返回 nullopt,结果仍然正确.
                }
                else if(seg.size() >= 2 && seg.size() <= 3 && seg[0] == 'F')
                {
                    unsigned int n = 0;
                    if(seg[1] == '0')
                        return std::nullopt;
                    for (std::size_t i = 1; i < seg.size(); ++i) 
                    {
                        if (seg[i] < '0' || seg[i] > '9')
                            return std::nullopt;
                    }

                    if(seg.size() == 2)
                    {
                        n = static_cast<unsigned>(seg[1] - '0');
                        if(n <= 0 || n > 9)
                            return std::nullopt;
                    } 
                    else
                    {
                        n = static_cast<unsigned>(seg[1] - '0') * 10 + static_cast<unsigned>(seg[2] - '0');
                        if(n <= 0 || n > 12)
                            return std::nullopt;
                    }
                        
                    VK = 0x70 + n - 1;
                    return Hotkey{kMod, VK};
                }
                else
                    return std::nullopt; 
            }
            segmentIndex = segmentIndex + 1;
            begin = pos + 1;
        }
    }
}  // namespace shotmark::core
