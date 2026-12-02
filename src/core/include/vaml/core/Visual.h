// Copyright (c) 2026 H.P. Hup. Licensed under the MIT License.
// Visual.h — vaml::Visual. Real per the NO MINIMAL REAL rule.
//
// Faithful 1:1 with WPF's System.Windows.Media.Visual
// (PresentationCore/System/Windows/Media/Visual.cs). This is the base of the
// render tree. WPF's DispatcherObject/Dispatcher affinity storage,
// DependencyObject internal plumbing, and the retained-mode DrawingContext
// command recording are the threading/GC/interop machinery the translation
// contract strips: the OBSERVABLE contract preserved here is a single-thread
// affinity ASSERTION, an explicit parent-owns child list, and a host-injectable
// render seam (on_render) replacing the Dispatcher-driven render pass.

#pragma once

#include <memory>
#include <vector>

#include "vaml/core/DependencyObject.h"
#include "vaml/core/export.h"

namespace vaml {

class Visual;

// Render seam: the host injects a renderer; Visual calls on_render().
// Replaces WPF's Dispatcher-driven OnRender/DrawingContext mechanism.
class VAML_CORE_EXPORT IVisualRenderer {
public:
    virtual ~IVisualRenderer() = default;
    virtual void render(Visual* visual) = 0;
};

class VAML_CORE_EXPORT Visual : public DependencyObject {
public:
    Visual();
    ~Visual() override;

    // Affinity assertion seam (DispatcherObject affinity stripped, contract kept).
    void verify_access();

    // Render pass entry — invokes the host renderer if one is attached.
    void render(IVisualRenderer* renderer);

    // Parent-owns child list (explicit ownership; no GC rooting).
    [[nodiscard]] Visual* get_visual_parent() const { return visual_parent_; }
    [[nodiscard]] const std::vector<Visual*>& get_visual_children() const { return visual_children_; }
    void add_visual_child(Visual* child);
    void remove_visual_child(Visual* child);

    [[nodiscard]] int get_visual_children_count() const { return static_cast<int>(visual_children_.size()); }

protected:
    virtual void on_render(IVisualRenderer* renderer);
    virtual void on_visual_parent_changed(Visual* old_parent, Visual* new_parent);

private:
    Visual* visual_parent_ = nullptr;
    std::vector<Visual*> visual_children_;
    Visual* visual_self_ = nullptr;
};

} // namespace vaml
