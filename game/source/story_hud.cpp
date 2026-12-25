#include "story_session.h"
#include "runtime/function/ui/game_canvas.h"
#include "runtime/function/ui/world_overlay.h"
#include "runtime/function/render/render_camera.h"
#include "runtime/function/render/render_system.h"
#include "runtime/function/global/global_context.h"
#include <algorithm>
#include <cmath>

namespace Narusaka
{
    using namespace Piccolo;
    namespace
    {
        struct Theme
        {
            const Json& ui;
            UIColor color(const char* name, UIColor fallback) const
            {
                const auto& c = ui["colors"][name];
                return c.is_array() ? rgba(c[0].int_value(),c[1].int_value(),c[2].int_value(),c[3].int_value()) : fallback;
            }
            float width(const char* id, float fallback) const
            {
                const auto& n = ui["widths"][id];
                return n.is_number() ? float(n.number_value()) : fallback;
            }
            const char* text(const char* id, const char* fallback) const
            {
                const auto& s = ui["text"][id];
                return s.is_string() ? s.string_value().c_str() : fallback;
            }
            UIColor navy = color("panel",rgba(15,30,43,244)), gold = color("gold",rgba(255,206,116));
            UIColor paper = color("paper",rgba(251,245,226)), teal = color("accent",rgba(125,221,201));
            UIColor muted = color("muted",rgba(174,190,197));
        };

        void badge(GameCanvas& canvas, Vector2 p, const std::string& text, UIColor color, float width, UIColor navy)
        {
            const auto extent = canvas.measure(text, width);
            canvas.fill(p, p + extent + Vector2(28,18), navy, 6);
            canvas.fill(p + Vector2(0,6), p + Vector2(3,extent.y+12), color, 3);
            canvas.text(p + Vector2(14,9), color, text, width);
        }
    }

    void StreetDemo::drawChatter(RenderCamera& camera, Vector2 origin, Vector2 size) const
    {
        if (!m_chat || talking() || m_map.overview() || size.x < 240 || size.y < 150) return;
        const bool reply = m_line % 2;
        const auto head = m_positions[reply ? m_chat->b : m_chat->a] + Vector3(0,0,2.04f);
        const auto at = projectLabel(camera.getPersProjMatrix()*camera.getViewMatrix(),head,origin,size);
        if (!at) return;
        GameCanvas canvas;
        const auto& text = m_chat->lines.array_items()[m_line].string_value();
        const float wrap = std::min(225.f, size.x-48);
        const auto box = canvas.measure(text, wrap, 17) + Vector2(26,16);
        if (box.x+12 > size.x || box.y+12 > size.y) return;
        const float left = std::clamp(at->x-box.x*.5f, origin.x+6, origin.x+size.x-box.x-6);
        const Vector2 corner(left,at->y-box.y-9);
        if (corner.y < origin.y+4) return;
        const float tail = std::clamp(at->x,left+12,left+box.x-12);
        const Theme ui {m_story.definition()["ui"]};
        const auto bg = reply ? ui.color("reply",rgba(208,244,233,248)) : ui.paper;
        canvas.triangle({tail-7,at->y-10},{tail+7,at->y-10},*at,bg);
        canvas.fill(corner,corner+box,bg,10);
        canvas.text(corner+Vector2(13,8),ui.navy,text,wrap,17);
    }

    void StreetDemo::draw(float x, float y, float width, float height) const
    {
        if (width < 240 || height < 150) return;
        GameCanvas canvas;
        GameCanvas::Clip clip({x,y}, {x+width,y+height});
        const auto& data = m_story.definition();
        const Theme ui {data["ui"]};
        const auto navy=ui.navy, gold=ui.gold, teal=ui.teal, paper=ui.paper, muted=ui.muted;
        if (!m_error.empty())
        {
            badge(canvas,{x+18,y+18},m_error,gold,width-64,navy);
            return;
        }
        const auto labelFor = [&](const std::string& id) -> const std::string& {
            const auto& name = data["profiles"][id]["label"].string_value();
            if (!name.empty()) return name;
            const auto& label = data["residents"][id]["label"].string_value();
            return label.empty() ? id : label;
        };
        const auto& stops = data["navigation"].array_items();
        if (!talking() && !m_nearby.empty())
        {
            const auto hint = ui.text("talk","[T]  交谈    ") + labelFor(m_nearby);
            badge(canvas,{x+(width-canvas.measure(hint,width-64).x-28)/2,y+height-118},hint,gold,width-64,navy);
        }
        if (!stops.empty() && !talking())
        {
            std::string guide = "[N]  导航   ";
            if (m_destination >= stops.size()) guide += "关闭";
            else
            {
                guide += stops[m_destination][1].string_value();
                if (m_map.arrived()) guide += "   已到达";
                else if (m_map.route().empty()) guide += "   暂无路线";
                else guide += "   " + std::to_string(int(std::ceil(m_map.remaining()))) + " m";
            }
            const auto& clues = data["clues"].object_items();
            const auto count = std::count_if(clues.begin(),clues.end(),[&](const auto& c){return m_story.hasClue(c.first);});
            if (count) guide += "    线索 " + std::to_string(count) + "/" + std::to_string(clues.size());
            badge(canvas,{x+18,y+18},guide,gold,width-64,navy);
            m_map.draw(canvas,x,y,width,height,canvas.measure(guide).x+64,m_positions);
            if (m_readTime>0 && !m_map.overview())
            {
                auto line = m_observation;
                if (count==clues.size()) line += "\n" + m_story.current()["objective"].string_value();
                badge(canvas,{x+18,y+66},line,paper,std::min(460.f,width*.55f),navy);
            }
            return;
        }
        if (!talking())
        {
            if (m_chat)
                if (auto camera = g_runtime_global_context.m_render_system->getRenderCamera())
                    drawChatter(*camera,{x,y},{width,height});
            const auto& state = m_story.current();
            std::string task = state["objective"].string_value();
            if (state["target"].is_string()) task += "   " + std::to_string(int(std::round(m_distance))) + " m";
            const auto& weather = data["climate"][m_story.weather()]["label"].string_value();
            auto clock = m_story.dateTime();
            if (!weather.empty()) clock += "  " + weather;
            clock += ui.text("journalHint","    [J] 手册");
            const auto wrap = width-64;
            const auto size = canvas.measure(task,wrap);
            if (!task.empty()) badge(canvas,{x+18,y+18},task,teal,wrap,navy);
            const float top = y+18+(task.empty() ? 0 : size.y+24);
            const auto label = canvas.measure(clock,0,14);
            canvas.fill({x+18,top},{x+42+label.x,top+24},navy,4);
            canvas.text({x+30,top+5},paper,clock,0,14);
            m_map.draw(canvas,x,y,width,height,std::max(size.x,label.x)+64,m_positions);
            return;
        }

        const float w = std::min(ui.width("dialogue",720.f),width-32), left = x+(width-w)/2, wrap = w-44;
        const auto& timeline = m_story.timeline();
        if (timeline.active())
        {
            if (timeline.opacity() > 0)
                canvas.fill({x,y},{x+width,y+height},rgba(0,0,0,uint8_t(std::round(timeline.opacity()*255))));
            canvas.text({x+width-142,y+14},muted,ui.text("skip","[Backspace] 跳过"),0,14);
            if (timeline.dialogue().is_null()) return;
        }
        const auto& line = timeline.active() ? timeline.dialogue() : m_story.dialogue();
        const auto& body = line["text"].string_value();
        const auto& choices = line["choices"].array_items();
        float content = canvas.measure(body,wrap).y + 12, selected = 0;
        auto option = [&](int i) {
            return (i == m_choice ? "> " : "  ") + (i < 9 ? "["+std::to_string(i+1)+"] " : std::string()) +
                   choices[i]["text"].string_value();
        };
        for (int i=0; i<int(choices.size()); ++i)
        {
            if (i == m_choice) selected = content;
            content += canvas.measure(option(i),wrap).y+6;
        }
        const float bottom = y+height-16, h = std::min(height-32,content+80), top = bottom-h;
        const float room = h-80;
        const auto maxLines = int(std::ceil(std::max(0.f,content-room)/canvas.fontSize()));
        if (m_scroll < 0)
            m_scroll = int(std::ceil(std::max(0.f,selected-room+canvas.fontSize()+8)/canvas.fontSize()));
        m_scroll = std::min(m_scroll,maxLines);
        const float focus = std::min(m_scroll*canvas.fontSize(),std::max(0.f,content-room));
        canvas.fill({left,top},{left+w,bottom},navy,10);
        canvas.fill({left+22,top},{left+92,top+3},teal,2);
        const auto& speaker = timeline.active() ? line["speaker"].string_value() : m_story.speaker();
        canvas.text({left+22,top+12},teal,speaker.empty() ? ui.text("narrator","旁白") :
                    speaker == "$player" ? ui.text("player","律") : labelFor(speaker));
        std::string keys = timeline.active() || m_choice < 0 ? ui.text("continue","[T] 继续") :
                           ui.text("choose","[上下] 选择   [Enter] 确认");
        if (content > room) keys += "   [PgUp/PgDn] 翻页";
        canvas.text({left+22,bottom-28},muted,keys,wrap,14);
        GameCanvas::Clip lines({left,top+42},{left+w,bottom-38});
        float at = top+42-focus;
        canvas.text({left+22,at},paper,body,wrap);
        at += canvas.measure(body,wrap).y+12;
        for (int i=0; i<int(choices.size()); ++i)
        {
            auto text = option(i);
            const float row = canvas.measure(text,wrap).y;
            if (at + row >= top+42 && at < bottom-38)
                canvas.text({left+22,at}, i == m_choice ? gold : m_story.available(i) ? paper : muted,text,wrap);
            at += row+6;
        }
    }

    void StorySession::drawJournal(float x, float y, float width, float height) const
    {
        GameCanvas canvas;
        const auto& story = m_demo.story();
        const auto& book = story.definition();
        const Theme ui {book["ui"]};
        const float w = std::min(width-32,ui.width("journal",650.f)), h = std::min(height-32,620.f);
        const Vector2 p {x+(width-w)/2,y+(height-h)/2};
        canvas.fill(p,p+Vector2(w,h),ui.navy,10);
        canvas.text(p+Vector2(20,16),ui.teal,ui.text("journal","调查手册    ")+story.dateTime());
        const float wrap = w-40;
        std::string entries = story.current()["objective"].string_value();
        static const Json defaults = Json::array {"quests","clues","items","relationships"};
        const auto& blocks = book["ui"]["journal"].is_array() ? book["ui"]["journal"] : defaults;
        for (const auto& block : blocks.array_items())
        {
            if (block=="quests")
            {
                entries += std::string("\n\n") + ui.text("quests","任务");
                for (const auto& [id,status] : story.quests())
                {
                    const auto& value = status.string_value();
                    entries += value == "active" ? "\n  [进行中] " : value == "completed" ? "\n  [已完成] " : "\n  [失败] ";
                    entries += book["quests"][id].string_value();
                }
            }
            else if (block=="clues")
            {
                entries += std::string("\n\n") + ui.text("clues","线索");
                for (const auto& [id,label] : book["clues"].object_items())
                    if (story.hasClue(id)) entries += "\n  " + label.string_value();
            }
            else if (block=="items")
            {
                entries += std::string("\n\n") + ui.text("items","物品");
                if (book["world"].is_object()) entries += "    " + std::to_string(story.money()) + ui.text("unit"," 元");
                for (const auto& [id,count] : story.items())
                    entries += "\n  " + book["items"][id].string_value() + "  x" + std::to_string(count.int_value());
            }
            else if (block=="relationships" && !book["profiles"].object_items().empty())
            {
                entries += std::string("\n\n") + ui.text("relationships","人物关系");
                for (const auto& [id, profile] : book["profiles"].object_items())
                {
                    if (!book["residents"][id].is_object()) continue;
                    entries += "\n  " + profile["label"].string_value() + " · " + profile["occupation"].string_value() +
                               "    好感 " + std::to_string(story.affection(id));
                }
            }
        }
        std::string controls = "[J] 返回   [PgUp/PgDn] 翻页";
        if (m_saves)
            controls += "\n[1-3] 档位 " + std::to_string(m_slot) + (m_slot_used ? "  有存档" : "  空") +
                        "   [F6] 保存   [F9] 读取   [F8] 恢复自动存档";
        else controls += "\n编辑器试玩不写入玩家存档";
        const float footer = h-canvas.measure(controls,wrap,15).y-16;
        canvas.text(p+Vector2(20,footer),ui.gold,controls,wrap,15);
        if (footer <= 64) return;
        const float room = footer-64;
        const float stride = std::max(1.f,room-canvas.fontSize());
        const float end = std::max(0.f,canvas.measure(entries,wrap).y-room);
        m_page = std::min(m_page,int(std::ceil(end/stride)));
        const float offset = std::min(m_page*stride,end);
        GameCanvas::Clip clip(p+Vector2(20,52),p+Vector2(w-20,footer-12));
        canvas.text(p+Vector2(20,52-offset),ui.paper,entries,wrap);
    }

    void StorySession::drawShop(float x, float y, float width, float height) const
    {
        GameCanvas canvas;
        const auto& story = m_demo.story();
        const auto& data = story.definition();
        const Theme ui {data["ui"]};
        const auto& shop = data["shops"][m_shop];
        const auto& stock = shop["stock"].object_items();
        const float w = std::min(width-24,ui.width("shop",480.f));
        const int rows = std::max(1, std::min(int(stock.size()),int((height-112)/32)));
        const int first = std::max(0,m_product-rows+1);
        const float h = 88 + rows*32;
        const Vector2 p {x+(width-w)/2,y+(height-h)/2};
        canvas.fill(p,p+Vector2(w,h),ui.navy,9);
        canvas.text(p+Vector2(16,12),ui.teal,shop["label"].string_value()+"    "+std::to_string(story.money())+ui.text("unit"," 元"));
        int i=0;
        for (const auto& [id,_] : stock)
        {
            const int row = i++-first;
            if (row<0 || row>=rows) continue;
            const auto& good=data["goods"][id];
            GameCanvas::Clip rowClip(p+Vector2(10,41+32*row),p+Vector2(w-10,72+32*row));
            const auto at=p+Vector2(16,46+32*row);
            const bool current=i-1==m_product;
            const auto label=(current ? "> " : "  ")+good["label"].string_value()+"    "+
                std::to_string(good["price"].int_value())+ui.text("unit"," 元")+"   x"+std::to_string(story.stock(m_shop,id));
            canvas.text(at,current ? ui.gold : ui.paper,label,0,16);
        }
        canvas.text(p+Vector2(16,h-29),ui.muted,ui.text("shopKeys","上下选择  Enter 购买  B 返回"),w-32,14);
    }

    void StorySession::draw(float x, float y, float width, float height) const
    {
        if (width < 240 || height < 150) return;
        GameCanvas canvas;
        GameCanvas::Clip clip({x,y},{x+width,y+height});
        const auto& data = m_demo.story().definition();
        const Theme ui {data["ui"]};
        if (m_resume)
        {
            const float w = std::min(430.f,width-42);
            badge(canvas,{x+(width-w-28)/2,y+height*.38f},
                  ui.text("resume","找到上次的进度\n\n[Enter] 继续游戏      [N] 重新开始"),ui.teal,w,ui.navy);
        }
        else if (m_shopping) drawShop(x,y,width,height);
        else if (m_journal) drawJournal(x,y,width,height);
        else
        {
            m_demo.draw(x,y,width,height);
            if (!talking() && !m_shop.empty())
            {
                const auto& shop = data["shops"][m_shop];
                auto prompt = ui.text("shopHint","[B] ")+shop["label"].string_value();
                if (!m_demo.story().shopOpen(m_shop)) prompt += "  "+shop["open"].string_value()+" - "+shop["close"].string_value();
                badge(canvas,{x+18,y+height-70},prompt,ui.gold,width-64,ui.navy);
            }
            if (!talking() && !m_demo.residentLine().empty())
                badge(canvas,{x+18,y+height*.53f},m_demo.residentLine(),ui.paper,width-64,ui.navy);
        }
        if (m_timeout > 0)
            badge(canvas,{x+18,y+height*.24f},m_notice,ui.gold,width-64,ui.navy);
    }
}
