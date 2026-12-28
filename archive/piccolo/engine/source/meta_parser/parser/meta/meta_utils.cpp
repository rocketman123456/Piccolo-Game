#include "common/precompiled.h"

#include "meta_utils.h"

namespace Utils
{
    std::string formatQualifiedName(std::string& source_string)
    {
        Utils::replace(source_string, '<', 'L');
        Utils::replace(source_string, ':', 'S');
        Utils::replace(source_string, '>', 'R');
        Utils::replace(source_string, '*', 'P');
        return source_string;
    }

    /// <summary>
    ///
    /// </summary>
    /// <param name="from"></param>
    /// <param name="to"></param>
    /// <returns></returns>
    fs::path makeRelativePath(const fs::path& from, const fs::path& to)
    {
        // Start at the root path and while they are the same then do nothing then when they first
        // diverge take the remainder of the two path and replace the entire from path with ".."
        // segments.
        std::string form_complete_string;
        std::string to_complete_string;

        /*remove ".." and "."*/
        (void)formatPathString(from.string(), form_complete_string);
        (void)formatPathString(to.string(), to_complete_string);

        fs::path form_complete = form_complete_string;
        fs::path to_complete   = to_complete_string;

        auto iter_from = form_complete.begin();
        auto iter_to   = to_complete.begin();

        // Loop through both
        while (iter_from != form_complete.end() && iter_to != to_complete.end() && (*iter_to) == (*iter_from))
        {
            ++iter_to;
            ++iter_from;
        }

        fs::path final_path;
        while (iter_from != form_complete.end())
        {
            final_path /= "..";

            ++iter_from;
        }

        while (iter_to != to_complete.end())
        {
            final_path /= *iter_to;

            ++iter_to;
        }

        return final_path;
    }

    void fatalError(const std::string& error)
    {
        std::cerr << "Error: " << error << std::endl;

        exit(EXIT_FAILURE);
    }

    std::vector<std::string> split(std::string input, std::string pat)
    {
        std::vector<std::string> ret_list;
        while (true)
        {
            size_t      index    = input.find(pat);
            std::string sub_list = input.substr(0, index);
            if (!sub_list.empty())
            {

                ret_list.push_back(sub_list);
            }
            input.erase(0, index + pat.size());
            if (index == -1)
            {
                break;
            }
        }
        return ret_list;
    }

    std::string getFileName(std::string path)
    {
        if (path.size() < 1)
        {
            return std::string();
        }
        std::vector<std::string> result = split(path, "/");
        if (result.size() < 1)
        {
            return std::string();
        }
        return result[result.size() - 1];
    }

    std::string getNameWithoutFirstM(std::string& name)
    {
        std::string result = name;
        if (name.size() > 2 && name[0] == 'm' && name[1] == '_')
        {
            result = name.substr(2);
        }
        return result;
    }

    std::string getNameWithoutContainer(std::string name)
    {

        size_t left  = name.find_first_of('<') + 1;
        size_t right = name.find_last_of('>');
        if (left > 0 && right < name.size() && left < right)
        {
            return name.substr(left, right - left);
        }
        else
        {
            throw std::runtime_error("Invalid container type " + name);
        }
    }

    std::string getStringWithoutQuot(std::string input)
    {
        size_t left  = input.find_first_of('\"') + 1;
        size_t right = input.find_last_of('\"');
        if (left > 0 && right < input.size() && left < right)
        {
            return input.substr(left, right - left);
        }
        else
        {
            return input;
        }
    }

    std::string trim(const std::string& context)
    {

        std::string ret_string = context;

        ret_string = ret_string.erase(0, ret_string.find_first_not_of(" "));
        ret_string = ret_string.erase(ret_string.find_last_not_of(" ") + 1);

        return ret_string;
    }

    std::string replace(std::string& source_string, std::string sub_string, const std::string new_string)
    {
        std::string::size_type pos = 0;
        while ((pos = source_string.find(sub_string)) != std::string::npos)
        {
            source_string.replace(pos, sub_string.length(), new_string);
        }
        return source_string;
    }

    std::string replace(std::string& source_string, char taget_char, const char new_char)
    {
        std::replace(source_string.begin(), source_string.end(), taget_char, new_char);
        return source_string;
    }

    std::string toUpper(std::string& source_string)
    {
        transform(source_string.begin(), source_string.end(), source_string.begin(), ::toupper);
        return source_string;
    }

    std::string join(std::vector<std::string> context_list, std::string separator)
    {
        std::string ret_string;
        if (context_list.size() == 0)
        {
            return ret_string;
        }
        ret_string = context_list[0];
        for (int index = 1; index < context_list.size(); ++index)
        {
            ret_string += separator + context_list[index];
        }

        return ret_string;
    }

    std::string trim(std::string& source_string, const std::string trim_chars)
    {
        size_t left_pos = source_string.find_first_not_of(trim_chars);
        if (left_pos == std::string::npos)
        {
            source_string = std::string();
        }
        else
        {
            size_t right_pos = source_string.find_last_not_of(trim_chars);
            source_string    = source_string.substr(left_pos, right_pos - left_pos + 1);
        }
        return source_string;
    }

    std::string loadFile(std::string path)
    {
        std::ifstream      iFile(path);
        std::string        line_string;
        std::ostringstream template_stream;
        if (!iFile)
            throw std::runtime_error("Cannot read " + path);
        while (std::getline(iFile, line_string))
        {
            template_stream << line_string << '\n';
        }
        if (iFile.bad())
            throw std::runtime_error("Error reading " + path);
        return template_stream.str();
    }

    void saveFile(const std::string& content, const std::string& output_file)
    {
        // Unchanged headers should not invalidate every translation unit that includes them.
        const std::string rendered = content + '\n';
        if (fs::exists(output_file) && loadFile(output_file) == rendered)
            return;
        std::ofstream output(output_file);
        output << rendered;
        output.close();
        if (!output)
            throw std::runtime_error("Cannot write " + output_file);
    }

    void replaceAll(std::string& resource_str, std::string sub_str, std::string new_str)
    {
        std::string::size_type pos = 0;
        while ((pos = resource_str.find(sub_str)) != std::string::npos)
        {
            resource_str = resource_str.replace(pos, sub_str.length(), new_str);
        }
        return;
    }

    unsigned long formatPathString(const std::string& path_string, std::string& out_string)
    {
        unsigned int ulRet             = 0;
        auto         local_path_string = path_string;
        fs::path     local_path;

        local_path = local_path_string;
        if (local_path.is_relative())
        {
            local_path_string = fs::current_path().string() + "/" + local_path_string;
        }

        replaceAll(local_path_string, "\\", "/");
        std::vector<std::string> subString = split(local_path_string, "/");
        std::vector<std::string> out_sub_string;
        for (auto p : subString)
        {
            if (p == "..")
            {
                out_sub_string.pop_back();
            }
            else if (p != ".")
            {
                out_sub_string.push_back(p);
            }
        }
        for (int i = 0; i < out_sub_string.size() - 1; i++)
        {
            out_string.append(out_sub_string[i] + "/");
        }
        out_string.append(out_sub_string[out_sub_string.size() - 1]);
        return 0;
    }
    std::string convertNameToUpperCamelCase(const std::string& name, std::string pat)
    {
        std::string ret_string;
        auto&& name_spilts = split(name, pat);
        for (auto& split_string : name_spilts)
        {
            split_string[0] = toupper(split_string[0]);
            ret_string.append(split_string);
        }
        return ret_string;
    }
} // namespace Utils
