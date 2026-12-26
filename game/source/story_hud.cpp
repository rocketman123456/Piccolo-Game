#include "story_session.h"
#include "runtime/function/ui/ui_document.h"
#include "runtime/resource/asset_manager/asset_manager.h"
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

        template<class Tag>
        UIDocument& document(const char* asset)
        {
            static UIDocument doc;
            static std::filesystem::path loaded;
            const auto path = g_runtime_global_context.m_asset_manager->getFullPath(asset);
            if (loaded != path)
            {
                doc.load(path);
                loaded = path;
            }
            return doc;
        }

        double ink(UIColor color) { return double(color); }

        void palette(UIDocument& doc, const Theme& ui)
        {
            doc.set("panel",ink(ui.navy));
            doc.set("accent",ink(ui.teal));
            doc.set("paper",ink(ui.paper));
            doc.set("gold",ink(ui.gold));
            doc.set("muted",ink(ui.muted));
        }

        void badge(GameCanvas& canvas, Vector2 p, const std::string& text, UIColor color, float width, UIColor navy,
                   bool stripe = true)
        {
            const float font = stripe ? canvas.fontSize() : 14.f;
            const auto extent = canvas.measure(text, width, font);
            auto& doc = document<struct Badge>("asset/ui/story-badge.ui.json");
            doc.set("background",ink(navy));
            doc.set("color",ink(color));
            doc.set("text",text);
            doc.set("fontSize",font);
            doc.set("stripe",stripe);
            doc.set("stripeHeight",extent.y+6);
            doc.set("radius",stripe ? 6 : 4);
            doc.set("textX",stripe ? 14 : 12);
            doc.set("textY",stripe ? 9 : 5);
            doc.set("textWidth",stripe ? width : extent.x+1);
            doc.set("wrap",stripe);
            doc.draw(p,{extent.x+(stripe ? 28.f : 24.f),stripe ? extent.y+18 : 24.f},false);
        }
    }

    void StreetDemo::drawChatter(RenderCamera& camera, Vector2 origin, Vector2 size) const
    {
        if (!m_chat || !m_chat_ready || talking() || m_map.overview() || size.x < 240 || size.y < 150) return;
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
        auto& doc = document<struct Bubble>("asset/ui/story-bubble.ui.json");
        doc.set("width",box.x);
        doc.set("height",box.y);
        doc.set("wrapWidth",wrap);
        doc.set("background",ink(bg));
        doc.set("color",ink(ui.navy));
        doc.set("text",text);
        doc.custom("tail",[tail, tip = *at, bg](GameCanvas& paint, UIRect) {
            paint.triangle({tail-7,tip.y-10},{tail+7,tip.y-10},tip,bg);
        });
        const Vector2 start(std::min(left,at->x),corner.y);
        doc.set("left",left-start.x);
        doc.draw(start,{std::max(left+box.x,at->x)-start.x,box.y+10},false);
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
            badge(canvas,{x+(width-canvas.measure(hint,width-64).x-28)/2,y+height-(stops.empty()?118:176)},hint,gold,width-64,navy);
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
            if (m_readTime>0 && !m_map.overview())
            {
                auto line = m_observation;
                if (count==clues.size()) line += "\n" + m_story.current()["objective"].string_value();
                badge(canvas,{x+18,y+66},line,paper,std::min(460.f,width*.55f),navy);
            }
            m_map.draw(x,y,width,height,canvas.measure(guide).x+64,m_positions);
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
            badge(canvas,{x+18,top},clock,paper,0,navy,false);
            m_map.draw(x,y,width,height,std::max(size.x,label.x)+64,m_positions);
            return;
        }

        const float w = std::min(ui.width("dialogue",720.f),width-32), left = x+(width-w)/2, wrap = w-44;
        const auto& timeline = m_story.timeline();
        if (timeline.active())
        {
            auto& overlay = document<struct Timeline>("asset/ui/story-timeline.ui.json");
            overlay.set("fade",ink(rgba(0,0,0,uint8_t(std::round(timeline.opacity()*255)))));
            overlay.set("skip",ui.text("skip","[Backspace] 跳过"));
            overlay.set("muted",ink(muted));
            overlay.draw({x,y},{width,height},false);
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
            content += canvas.measure(option(i),wrap).y + (i+1 < int(choices.size()) ? 6 : 0);
        }
        const float bottom = y+height-16, h = std::min(height-32,content+80), top = bottom-h;
        const float room = h-80;
        const auto maxLines = int(std::ceil(std::max(0.f,content-room)/canvas.fontSize()));
        if (m_scroll < 0)
        {
            const float rowHeight = m_choice >= 0 && m_choice < int(choices.size())
                ? canvas.measure(option(m_choice),wrap).y : 0;
            m_scroll = int(std::ceil(std::max(0.f,selected+rowHeight+8-room)/canvas.fontSize()));
        }
        m_scroll = std::min(m_scroll,maxLines);
        const float focus = std::min(m_scroll*canvas.fontSize(),std::max(0.f,content-room));
        auto& doc = document<struct Dialogue>("asset/ui/story-dialogue.ui.json");
        palette(doc,ui);
        const auto& speaker = timeline.active() ? line["speaker"].string_value() : m_story.speaker();
        doc.set("speaker",speaker.empty() ? ui.text("narrator","旁白") :
                speaker == "$player" ? ui.text("player","律") : labelFor(speaker));
        std::string keys = timeline.active() || m_choice < 0 ? ui.text("continue","[T] 继续") :
                           ui.text("choose","[上下] 选择   [Enter] 确认");
        if (content > room) keys += "   [PgUp/PgDn] 翻页";
        doc.set("keys",keys);
        doc.set("body",body);
        doc.set("width",wrap);
        doc.set("room",room);
        doc.set("offset",focus);
        doc.set("footer",h-28);
        if (m_choiceIndex!=m_choice || m_choiceVersion!=m_story.revision() || m_choiceSource!=line["choices"])
        {
            m_choiceIndex=m_choice; m_choiceVersion=m_story.revision(); m_choiceSource=line["choices"];
            Json::array options;
            options.reserve(choices.size());
            for (int i=0; i<int(choices.size()); ++i)
            {
                const bool available=m_story.available(i);
                options.emplace_back(Json::object{{"text",option(i)},{"enabled",available},{"disabledColor",ink(muted)},
                    {"color",ink(i==m_choice ? gold : available ? paper : muted)},
                    {"background",ink(i==m_choice ? rgba(100,75,39,224) : 0)}});
            }
            m_choiceRows=std::move(options);
        }
        doc.set("choices",m_choiceRows);
        doc.on("scroll",[this,lineHeight=canvas.fontSize()](int offset){ m_scroll=int(std::round(offset/lineHeight)); });
        doc.on("choose",[this](int i) { m_clickedChoice = i; });
        doc.on("continue",[this](int) { m_clickedChoice = m_choice; });
        doc.draw({left,top},{w,h});
    }

    void StorySession::drawJournal(float x, float y, float width, float height) const
    {
        GameCanvas canvas;
        const auto& story = m_demo.story();
        const auto& book = story.definition();
        const Theme ui {book["ui"]};
        const float w = std::min(width-32,ui.width("journal",650.f)), h = std::min(height-32,620.f);
        const Vector2 p {x+(width-w)/2,y+(height-h)/2};
        auto& doc = document<struct Journal>("asset/ui/story-journal.ui.json");
        palette(doc,ui);
        doc.set("title",ui.text("journal","调查手册    ")+story.dateTime());
        const float wrap = w-40;
        auto& entries=m_entries;
        if (m_bookVersion!=story.revision())
        {
        m_bookVersion=story.revision();
        entries = story.current()["objective"].string_value();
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
        }
        std::string controls = "[J] 返回   [PgUp/PgDn] 翻页";
        if (m_saves)
            controls += "\n[1-3] 档位 " + std::to_string(m_slot) + (m_slot_used ? "  有存档" : "  空") +
                        "   [F6] 保存   [F9] 读取   [F8] 恢复自动存档";
        else controls += "\n编辑器试玩不写入玩家存档";
        const float footer = h-canvas.measure(controls,wrap,15).y-16;
        const float room = footer-64;
        doc.set("controls",controls);
        doc.set("footer",footer);
        doc.set("entriesVisible",room > 0);
        if (room > 0)
        {
            const float stride = std::max(1.f,room-canvas.fontSize());
            const float end = std::max(0.f,canvas.measure(entries,wrap).y-room);
            m_page = std::min(m_page,int(std::ceil(end/stride)));
            doc.on("scroll",[this,stride](int offset){ m_wheelOffset=offset; m_wheelPage=m_page=int(offset/stride); });
            if (m_wheelPage!=m_page) m_wheelOffset=-1;
            doc.set("offset",std::min(m_wheelOffset>=0 ? float(m_wheelOffset) : m_page*stride,end));
            doc.set("entries",entries);
            doc.set("room",room);
        }
        doc.draw(p,{w,h});
    }

    void StorySession::drawShop(float x, float y, float width, float height) const
    {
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
        auto& doc = document<struct Shop>("asset/ui/story-shop.ui.json");
        palette(doc,ui);
        doc.set("title",shop["label"].string_value()+"    "+std::to_string(story.money())+ui.text("unit"," 元"));
        if (m_stockShop!=m_shop || m_stockProduct!=m_product || m_stockRows!=rows || m_shopVersion!=story.revision())
        {
        m_stockShop=m_shop; m_stockProduct=m_product; m_stockRows=rows; m_shopVersion=story.revision();
        Json::array items;
        int i=0;
        for (const auto& [id,_] : stock)
        {
            const int row = i++-first;
            if (row<0 || row>=rows) continue;
            const auto& good=data["goods"][id];
            const bool current=i-1==m_product;
            const auto label=(current ? "> " : "  ")+good["label"].string_value()+"    "+
                std::to_string(good["price"].int_value())+ui.text("unit"," 元")+"   x"+std::to_string(story.stock(m_shop,id));
            items.emplace_back(Json::object{{"text",label},{"color",ink(current ? ui.gold : ui.paper)},
                {"background",ink(current ? rgba(100,75,39,224) : 0)}});
        }
        m_stockRowsData=std::move(items);
        }
        doc.set("stock",m_stockRowsData);
        doc.set("footer",h-29);
        doc.set("keys",ui.text("shopKeys","上下选择  Enter 购买  B 返回"));
        doc.on("buy",[this,first](int i) { m_clickedProduct = first+i; });
        doc.draw(p,{w,h});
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
