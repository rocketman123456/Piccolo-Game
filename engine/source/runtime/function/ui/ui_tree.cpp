#include "ui_tree.h"
#include "ui_media.h"
#include <algorithm>
#include <cstdlib>
#include <cmath>

namespace Piccolo::UI
{
    float number(const Json& v, float fallback)
    {
        return v.is_number() && std::isfinite(float(v.number_value())) ? float(v.number_value()) : fallback;
    }
    bool flag(const Json& v, bool fallback) { return v.is_bool() ? v.bool_value() : fallback; }
    UIColor color(const Json& v, UIColor fallback)
    {
        if (v.is_number()) return UIColor(std::clamp(v.number_value(), 0., 4294967295.));
        if (v.array_items().size() < 3) return fallback;
        auto channel = [&](int i) { return uint8_t(std::clamp(number(v[i], 255), 0.f, 255.f)); };
        return rgba(channel(0), channel(1), channel(2), channel(3));
    }
    namespace
    {
        float length(const Json& v, float span, float unit, float fallback)
        {
            const auto& s = v.string_value();
            if (!s.empty() && s.back() == '%')
            {
                char* end;
                const float n = std::strtof(s.c_str(), &end);
                if (end == s.c_str() + s.size() - 1 && std::isfinite(n)) return span * (n / 100);
            }
            return v.is_number() ? number(v) * unit : fallback;
        }
        Insets insets(const Json& v, float unit)
        {
            if (v.is_array()) return {{number(v[0])*unit, number(v[1])*unit}, {number(v[2])*unit, number(v[3])*unit}};
            const Vector2 all(number(v)*unit);
            return {all, all};
        }
        Vector2 positive(Vector2 v) { return {std::max(0.f,v.x),std::max(0.f,v.y)}; }
        Vector2 alignment(const std::string& a)
        {
            if (a.empty()) return {};
            return {a.find("left") != std::string::npos ? 0.f : a.find("right") != std::string::npos ? 1.f : .5f,
                    a.find("top") != std::string::npos ? 0.f : a.find("bottom") != std::string::npos ? 1.f : .5f};
        }
        const Json& lookup(const Values& data, const std::string& key)
        {
            static const Json empty;
            auto it = data.find(key);
            return it == data.end() ? empty : it->second;
        }
        Json resolve(const Json& source, const Values& data)
        {
            Json::object result;
            for (const auto& [key, value] : source.object_items())
            {
                const auto& s = value.string_value();
                if (s.size() < 2 || s.front() != '$') continue;
                if (result.empty()) result = source.object_items();
                result[key] = lookup(data, s.substr(1));
            }
            return result.empty() ? source : Json(std::move(result));
        }
    }

    bool Node::bind(const Json& source, const Values& data, const std::string& fallbackId,
                    const std::filesystem::path& dir, bool active, const std::string& prefix, bool resolved)
    {
        this->source = source;
        invalid = true;
        inherited = active;
        fallback = fallbackId;
        scope = prefix;
        literal = resolved;
        dependencies.clear();
        if (stats) ++stats->bound;
        if (!resolved) for (const auto& [key,v] : source.object_items())
        {
            const auto& s = v.string_value();
            if (s.size()>1 && s.front()=='$') dependencies.emplace(s.substr(1),lookup(data,s.substr(1)));
        }
        const auto oldScroll = props["scrollY"];
        props = resolved ? source : resolve(source, data);
        if (!flag(props["visible"])) return false;
        const auto previousId = id;
        id = props["id"].string_value().empty() ? fallbackId : prefix + props["id"].string_value();
        type = props["type"].string_value();
        enabled = active && flag(props["enabled"]);
        pointerOnly = flag(props["pointerOnly"], false);
        virtualized = type == "List" && flag(props["virtual"],false);
        scroller = virtualized || type == "Scroll" || flag(props["scrollable"], false);
        if (previousId != id)
        {
            scrollY = 0;
            highlighted = false;
        }
        if (previousId != id || oldScroll != props["scrollY"]) scrollY = number(props["scrollY"], scrollY);
        action = props["onClick"].string_value();
        focusable = enabled && (type == "Button" || type == "Input" || !action.empty() || !props["payload"].is_null() ||
                                props["onPress"].is_string() || props["onDrag"].is_string() || props["onDrop"].is_string());
        index = props["index"].int_value();
        const auto& binding = props["bind"].string_value();
        const auto& value = lookup(data, binding);
        if (!binding.empty() || type=="Input" || props["control"].is_string())
        {
            const auto& key = binding.empty() ? id : binding;
            boundValue = lookup(data,key);
            dependencies[key] = boundValue;
        }
        if (type == "Progress" && !binding.empty())
        {
            auto fields = props.object_items();
            fields["value"] = value;
            props = std::move(fields);
        }
        const auto& label = !binding.empty() && type != "List" && type != "Progress" ? value : props["text"];
        text = label.is_number() ? label.dump() : label.string_value();
        if (type == "Input" && binding.empty() && data.count(id)) text = data.at(id).string_value();
        const auto& control = props["control"].string_value();
        if (!control.empty())
        {
            if (boundValue.is_null()) boundValue = props["value"];
            text = props["text"].string_value();
            if (control=="Checkbox" || control=="Toggle") text = (boundValue.bool_value() ? "[x] " : "[ ] ")+text;
            if (control=="Radio") text = (boundValue==props["option"] ? "(*) " : "( ) ")+text;
            if (control=="Stepper") text = "-   "+std::to_string(boundValue.int_value())+"   +";
            if (control=="Dropdown") text = props["options"][boundValue.int_value()].string_value()+"  v";
            if (control=="Tabs")
            {
                int i=0;
                for (const auto& option : props["options"].array_items())
                {
                    const bool selected = i++==boundValue.int_value();
                    text += selected ? "["+option.string_value()+"] " : option.string_value()+" ";
                }
            }
        }
        auto path = [&](const Json& v) { return v.string_value().empty() ? std::filesystem::path() : dir / v.string_value(); };
        font = path(props["font"]);
        image = path(props["image"]);
        size_t count = 0;
        auto add = [&](const Json& child, const std::string& name, const std::string& scope, bool row = false) -> Node* {
            if (count == children.size()) children.emplace_back();
            else if (!row && children[count].fallback!=name)
            {
                // A sibling appeared or disappeared; keep the visible node's local scroll and animation.
                auto first=children.begin()+count;
                auto old=std::find_if(first,children.end(),[&](const Node& n){ return n.fallback==name; });
                if (old==children.end()) children.emplace(first);
                else std::iter_swap(first,old);
            }
            children[count].stats = stats;
            if (!children[count].bind(child, data, name, dir, enabled, scope, row)) return nullptr;
            return &children[count++];
        };
        size_t ordinal = 0;
        const auto childScope = flag(props["scoped"],false) ? id+"." : prefix;
        for (const auto& child : props["children"].array_items())
        {
            if (control=="PageView" && int(ordinal)!=boundValue.int_value()) { ++ordinal; continue; }
            const auto& visibility = child["visible"].string_value();
            if (visibility.size()>1 && visibility[0]=='$')
            {
                const auto key=visibility.substr(1);
                const auto& visible=lookup(data,key);
                dependencies[key]=visible;
                if (!flag(visible)) { ++ordinal; continue; }
            }
            else if (!flag(child["visible"])) { ++ordinal; continue; }
            add(child, id + ".child" + std::to_string(ordinal++), childScope);
        }
        if (type == "List")
        {
            items = binding.empty() ? props["items"] : value;
            if (control=="Tree")
            {
                Json::array flat;
                auto visit = [&](auto&& self,const Json& tree,const std::string& prefix,int depth) -> void {
                    int i=0;
                    for (const auto& entry : tree.array_items())
                    {
                        const auto path = prefix+std::to_string(i++);
                        const auto toggle = id+".open."+path;
                        const auto& open = lookup(data,toggle);
                        const bool expanded = flag(open,flag(entry["expanded"],false));
                        const bool branch = !entry["children"].array_items().empty();
                        auto row = entry.object_items();
                        row["key"]=path;
                        row["text"]=std::string(depth*2,' ')+(branch ? (expanded ? "- " : "+ ") : "  ")+(entry.is_string() ? entry.string_value() : entry["text"].string_value());
                        if (branch) { dependencies[toggle]=open; row["toggleKey"]=toggle; row["expanded"]=expanded; }
                        flat.emplace_back(std::move(row));
                        if (expanded) self(self,entry["children"],path+".",depth+1);
                    }
                };
                visit(visit,items,"",0);
                items=std::move(flat);
            }
            const auto& rows = items.array_items();
            const int per = int(std::clamp(number(props["pageSize"], float(rows.size())), 1.f, float(std::max<size_t>(1,rows.size()))));
            pages = rows.empty() ? 1 : 1 + (int(rows.size()) - 1) / per;
            page = int(std::clamp(props["page"].number_value(), 0., double(pages - 1)));
            const int start = page * per;
            const int end = start + std::min(int(rows.size()) - start, per);
            pageStart = start; pageEnd = end;
            columns = props["layout"].string_value()=="grid" ? std::max(1,props["columns"].int_value()) : 1;
            firstRow = start; lastRow = end;
            if (virtualized)
            {
                const float u = lastUnit>0 ? lastUnit : 1;
                pitch = (number(props["rowHeight"])+number(props["spacing"]))*u;
                const float h = length(props["height"],lastSpace.y,u,lastSpace.y);
                const int lines = (end-start+columns-1)/columns;
                scrollY = std::clamp(scrollY,0.f,std::max(0.f,lines*pitch-number(props["spacing"])*u-h+insets(props["padding"],u).total().y));
                const int line = int(scrollY/pitch);
                firstRow = start+std::max(0,line-1)*columns;
                lastRow = std::min(end,start+(line+int(std::ceil(std::max(0.f,h)/pitch))+2)*columns);
            }
            for (const auto& [key,v] : props["row"].object_items())
                if (const auto& s = v.string_value(); s.size()>1 && s[0]=='$') dependencies[s.substr(1)] = lookup(data,s.substr(1));
            const Json prototype = resolve(props["row"], data);
            for (int i = firstRow; i < lastRow; ++i)
            {
                auto row = prototype.object_items();
                row.try_emplace("type", "Button");
                if (rows[i].is_object())
                {
                    for (const auto& [k,v] : rows[i].object_items())
                        if (k != "children" && k != "row" && k != "type" && k != "bind" && k != "items") row[k] = v;
                }
                else if (control=="Table" && rows[i].is_array())
                {
                    Json::array cells;
                    for (const auto& cell : rows[i].array_items()) cells.emplace_back(Json::object{{"type","Text"},{"text",cell}});
                    row["layout"]="horizontal";
                    row["children"]=std::move(cells);
                }
                else row["text"] = rows[i];
                if (virtualized) row["height"] = props["rowHeight"];
                const auto name = rowId(i);
                row.erase("id");
                if (auto* item = add(row, name, name + ".", true))
                {
                    item->index = i;
                    item->pointerOnly |= pointerOnly;
                    if (props["onSelect"].is_string())
                    {
                        item->action = props["onSelect"].string_value();
                        item->focusable = item->enabled;
                    }
                }
            }
        }
        children.resize(count);
        return true;
    }

    std::string Node::rowId(int i) const
    {
        const auto& key = props["key"].string_value();
        const auto& v = items[i][key.empty() ? "key" : key];
        return id+"."+(v.is_string() ? v.string_value() : v.is_number() ? v.dump() : std::to_string(i));
    }

    int Node::refresh(const Values& data,const std::filesystem::path& dir)
    {
        int level = 0;
        for (auto& [key,old] : dependencies)
        {
            const auto& value = lookup(data,key);
            if (old == value) continue;
            bool direct = false;
            const auto token = "$"+key;
            for (const auto& [k,v] : source.object_items()) if (v.string_value()==token)
            {
                direct = true;
                if (k=="x" || k=="y") level = std::max(level,1);
                else if (k!="color" && k!="background" && k!="selected" && k!="border" && k!="tint" && k!="hover" && k!="pressed") level = 3;
            }
            if (!direct || props["bind"].string_value()==key || type=="List" || type=="Input") level = 3;
            if (level==3)
            {
                bind(source,data,fallback,dir,inherited,scope,literal);
                return 3;
            }
            const auto next = resolve(source,data);
            Vector2 delta(number(next["x"])-number(props["x"]),number(next["y"])-number(props["y"]));
            offset += delta*lastUnit; baseOffset += delta*lastUnit;
            props = next; old = value;
            if (stats) ++stats->bound;
        }
        for (auto& child : children) level = std::max(level,child.refresh(data,dir));
        invalid |= level>=2;
        return level;
    }

    bool Node::updateWindow(const Values& data,const std::filesystem::path& dir)
    {
        if (virtualized)
        {
            const float step = (number(props["rowHeight"])+number(props["spacing"]))*lastUnit;
            const int line = int(scrollY/step);
            if (step!=pitch || firstRow!=pageStart+std::max(0,line-1)*columns ||
                lastRow!=std::min(pageEnd,pageStart+(line+int(std::ceil(extent.y/step))+2)*columns))
            {
                bind(source,data,fallback,dir,inherited,scope,literal);
                return true;
            }
        }
        bool changed = false;
        for (auto& child : children) changed |= child.updateWindow(data,dir);
        invalid |= changed;
        return changed;
    }

    void Node::measure(GameCanvas& canvas, Vector2 available, float unit)
    {
        if (!invalid && lastSpace==available && lastUnit==unit && lastFont==canvas.fontSize()) { offset = baseOffset; return; }
        lastFont=canvas.fontSize();
        if (stats) ++stats->measured;
        lastSpace = available; lastUnit = unit; invalid = false;
        margin = insets(props["margin"], unit);
        padding = insets(props["padding"], unit);
        available = positive(available - margin.total());
        const float maxW = std::max(0.f, length(props["maxWidth"], available.x, unit, available.x));
        const float maxH = std::max(0.f, length(props["maxHeight"], available.y, unit, 1e8f));
        const bool autoWidth = props["width"].string_value() == "auto";
        const bool autoHeight = props["height"].is_null() || props["height"].string_value() == "auto";
        extent = positive({std::min(maxW,length(props["width"],available.x,unit,available.x)),
                           std::min(maxH,length(props["height"],available.y,unit,available.y))});
        const auto inner = positive(extent - padding.total());
        fontSize = std::max(1.f, number(props["fontSize"], canvas.fontSize()) * unit);
        wrap = type != "Input" && flag(props["wrap"]) ? inner.x : 0;
        textSize = {};
        if (!text.empty())
        {
            UIFontScope scope(font);
            textSize = canvas.measure(text, wrap, fontSize);
            if (stats) ++stats->textMeasures;
        }
        if (type == "Input" || type == "Button" || type == "Progress") textSize.y = std::max(textSize.y,fontSize);
        const auto& layout = props["layout"].string_value();
        const bool horizontal = layout == "horizontal" || layout == "flex";
        const bool grid = layout == "grid";
        const bool flow = horizontal || grid || layout == "vertical" || (layout.empty() && (type == "List" || type == "Scroll"));
        const float gap = number(props["spacing"]) * unit;
        const int cols = grid ? std::max(1,props["columns"].int_value()) : horizontal ? std::max(1,int(children.size())) : 1;
        const float cell = std::max(0.f, (inner.x - gap*(cols-1)) / cols);
        Vector2 content = textSize;
        float rowY = 0, rowH = 0, nextX = 0;
        int col = 0;
        auto weight = [](const Node& c){ return std::max(0.f,number(c.props["flex"],c.type=="Spacer" ? 1.f : 0.f)); };
        float total = 0, free = (horizontal ? inner.x : inner.y)-gap*std::max(0,int(children.size())-1);
        if (flow && !grid) for (auto& child : children) total += weight(child);
        if (total>0) for (auto& child : children) if (!weight(child))
        {
            child.measure(canvas,inner,unit);
            const auto outer = child.extent+child.margin.total();
            free -= horizontal ? outer.x : outer.y;
        }
        for (auto& child : children)
        {
            if (flow && col == cols) { rowY += rowH + gap; rowH = nextX = 0; col = 0; }
            if (virtualized)
            {
                rowY = ((child.index-pageStart)/columns)*pitch;
                col = (child.index-pageStart)%columns;
            }
            const float width = grid || (!total && horizontal && child.props["width"].is_null()) ? cell : inner.x;
            if (total && weight(child))
            {
                const float allot = std::max(0.f,free)*weight(child)/total;
                child.measure(canvas,horizontal ? Vector2(allot,inner.y) : Vector2(width,allot),unit);
                if (!horizontal) child.extent.y = std::max(0.f,allot-child.margin.total().y);
            }
            else if (!total) child.measure(canvas, {width,inner.y}, unit);
            const auto outer = child.extent + child.margin.total();
            child.offset += flow ? Vector2(grid ? (cell+gap)*col : nextX, rowY) : Vector2();
            content.makeCeil(outer + child.offset - child.margin.start);
            rowH = std::max(rowH, outer.y);
            nextX += outer.x + gap;
            ++col;
        }
        if (virtualized) content.y = std::max(0.f,((pageEnd-pageStart+columns-1)/columns)*pitch-gap);
        if (autoWidth) extent.x = std::min(extent.x,content.x + padding.total().x);
        if (autoHeight) extent.y = std::min(maxH,content.y + padding.total().y);
        extent.x = std::min(maxW,std::max(extent.x,length(props["minWidth"],available.x,unit,0)));
        extent.y = std::min(maxH,std::max(extent.y,length(props["minHeight"],available.y,unit,0)));
        const auto room = positive(extent - padding.total());
        for (auto& child : children)
        {
            auto anchor = alignment(child.props["anchor"].string_value());
            if (flow) { anchor.y = 0; if (horizontal || grid) anchor.x = 0; }
            child.offset += padding.start + (room - child.extent - child.margin.total()) * anchor;
        }
        overflow = positive(content - room);
        scrollY = std::clamp(scrollY,0.f,overflow.y);
        baseOffset = offset = margin.start + Vector2(number(props["x"]),number(props["y"])) * unit;
    }

    void Node::place(Vector2 origin, UIRect bounds, std::vector<Node*>& order)
    {
        if (order.empty()) origin += (bounds.size - extent - margin.total()) * alignment(props["anchor"].string_value());
        box = {origin + offset, extent};
        clip = bounds;
        order.push_back(this);
        if (scroller || flag(props["clip"],false))
        {
            auto end = bounds.pos + bounds.size;
            end.makeFloor(box.pos + extent - padding.end);
            bounds.pos.makeCeil(box.pos + padding.start);
            bounds.size = positive(end - bounds.pos);
        }
        for (auto& child : children) child.place(box.pos - Vector2(0,scroller ? scrollY : 0), bounds, order);
    }

    bool Node::reveal(const std::string& target, UIRect& area)
    {
        if (id == target) { area = box; return true; }
        if (virtualized && target.compare(0,id.size()+1,id+".")==0)
            for (int i=pageStart;i<pageEnd;++i) if (rowId(i)==target)
            {
                const float top = (i-pageStart)/columns*pitch;
                const float h = number(props["rowHeight"])*lastUnit;
                scrollY = std::clamp(std::min(top,std::max(scrollY,top+h-extent.y+padding.total().y)),0.f,overflow.y);
                area = {box.pos+padding.start+Vector2(0,top-scrollY),{extent.x,h}};
                return true;
            }
        for (auto& child : children)
        {
            if (!child.reveal(target,area)) continue;
            if (scroller)
            {
                const float top = area.pos.y - box.pos.y - padding.start.y;
                const float bottom = top + area.size.y - extent.y + padding.total().y;
                const float previous = scrollY;
                scrollY = std::clamp(scrollY + std::min(top,std::max(0.f,bottom)),0.f,overflow.y);
                area.pos.y += previous - scrollY;
            }
            return true;
        }
        return false;
    }
}
