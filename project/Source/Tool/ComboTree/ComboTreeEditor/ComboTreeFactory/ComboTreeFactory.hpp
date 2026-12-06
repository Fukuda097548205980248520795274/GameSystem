#pragma once
#include <string>
#include "ComboTree/ComboTree.hpp"
#include "../ComboTreeData/ComboTreeData.hpp"

class ComboTreeFactory
{
public:

    /// @brief コンボツリーを生成する（エディタ上のノードとリンクから）
    /// @param editorNodes 
    /// @param editorLinks 
    /// @param character 
    /// @return 
    static std::unique_ptr<ComboTree> CreateTree(const std::vector<ComboEditorNode>& editorNodes, const std::vector<ComboEditorLink>& editorLinks, Entity entity);
};

