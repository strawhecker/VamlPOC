#pragma once
// ITextView — 1:1 with PresentationFramework/System/Windows/Documents/ITextView.cs
// (internal interface, 901 lines; the interface declaration proper is ~441 lines,
// the rest is the four Bring*IntoViewCompleted* EventArgs/delegate types, below).
//
// "An interface representing the presentation of an ITextContainer. Its methods
//  reveal document structure, including line layout, hit testing, and character
//  bounding boxes. Layouts that support TextView must implement IServiceProvider
//  and support GetService(typeof(TextView)) method calls." (ITextView.cs:16-26)
//
// C++ mappings (identical to the sibling text interfaces ITextContainer /
// ITextPointer / ITextSelection — NOT guessed):
//   C# ITextPointer         -> ::vaml::ITextPointer*
//   C# ITextContainer       -> ::vaml::ITextContainer*
//   C# UIElement (RenderScope) -> ::vaml::UIElement*
//   C# Point                -> ::vaml::Point   (Geometry.h — the shared value type)
//   C# Rect                 -> ::vaml::Rect    (Geometry.h)
//   C# Transform (out)      -> std::shared_ptr<::vaml::Transform>&  (object payload)
//   C# Geometry (return)    -> std::shared_ptr<::vaml::Geometry>    (object payload;
//                              matches Value::Geometry's shared_ptr convention)
//   C# ReadOnlyCollection<GlyphRun>  -> std::vector<std::shared_ptr<::vaml::GlyphRun>>
//   C# ReadOnlyCollection<TextSegment> -> std::vector<std::shared_ptr<::vaml::TextSegment>>
//                                          (matches ITextRange.h's existing mapping)
//   C# TextSegment (return) -> ::vaml::TextSegment  (by value; forward-declared here —
//                              legal in a pure-virtual declaration; the real struct
//                              lands with the TextSegment translation)
//   C# double               -> double  (scalar layout coordinate; WPF-exact)
//   C# object (userState)   -> (see OMITTED-THREADING below — only used by async)
// By-value / object return types are forward-declared here (legal in pure-virtual
// declarations); implementers + consumers include the concrete headers.
//
// TRACKING: S1505 (engine core, step 2 — interface only; the concrete TextView is a
// later large component. This header is header-only, exactly like ITextContainer.h /
// ITextSelection.h — a pure internal interface carries no .cpp).
//
// -----------------------------------------------------------------------------
// OMITTED-THREADING (dispatch/async machinery stripped per the translation contract;
// NOT translated, NOT replaced with an invented in-core equivalent). Each row exists
// ONLY to service the Dispatcher-backed async bring-into-view path (WPF schedules the
// bring via BeginInvoke at a DispatcherPriority and raises a Completed event):
//   ITextView.cs:394  void BringPositionIntoViewAsync(ITextPointer, object userState)
//   ITextView.cs:400  void BringPointIntoViewAsync(Point, object userState)
//   ITextView.cs:411  void BringLineIntoViewAsync(ITextPointer, double, int, object)
//   ITextView.cs:422  void BringPageIntoViewAsync(ITextPointer, Point, int, object)
//   ITextView.cs:429  void CancelAsync(object userState)
//   ITextView.cs:536  event BringPositionIntoViewCompletedEventHandler BringPositionIntoViewCompleted
//   ITextView.cs:~540 event BringPointIntoViewCompletedEventHandler    BringPointIntoViewCompleted
//   ITextView.cs:~545 event BringLineIntoViewCompletedEventHandler     BringLineIntoViewCompleted
//   ITextView.cs:~550 event BringPageIntoViewCompletedEventHandler     BringPageIntoViewCompleted
//   ITextView.cs:394-561 (companion types) BringPositionIntoViewCompletedEventArgs,
//                     BringPointIntoViewCompletedEventArgs, BringLineIntoViewCompletedEventArgs,
//                     BringPageIntoViewCompletedEventArgs (all : AsyncCompletedEventArgs) and
//                     their four `internal delegate void ...CompletedEventHandler(...)`.
// The OBSERVABLE contract (a position/point/line/page is brought into view) is owned by
// the concrete TextView's synchronous bring logic at its own step; the async scheduling
// seam is host-injected (the stripped Dispatcher is the host's concern), never a member
// of this contract. Do NOT backfill — this is a deliberate strip, recorded, not silent.
// -----------------------------------------------------------------------------

#include <functional>
#include <memory>
#include <vector>

#include "vaml/core/export.h"
#include "vaml/core/Geometry.h"        // Point, Rect
#include "vaml/core/LogicalDirection.h"

namespace vaml {

class ITextPointer;
class ITextContainer;
class UIElement;
class Transform;
class Geometry;
class GlyphRun;
class TextSegment;

class VAML_CORE_EXPORT ITextView
{
public:
    virtual ~ITextView() = default;

    //------------------------------------------------------
    //  Internal Methods (ITextView.cs:38-482)
    //------------------------------------------------------

    // ITextView.cs:59 — ITextPointer matching the supplied Point.
    virtual ITextPointer* GetTextPositionFromPoint(Point point, bool snapToText) = 0;

    // ITextView.cs:93 — height + offset of the object/character at `position`.
    virtual Rect GetRectangleFromTextPosition(ITextPointer* position) = 0;

    // ITextView.cs:132 — untransformed rect + the aggregate transform (out).
    virtual Rect GetRawRectangleFromTextPosition(ITextPointer* position,
                                                 std::shared_ptr<Transform>& transform) = 0;

    // ITextView.cs:140 — tight bounding geometry for a text range.
    virtual std::shared_ptr<Geometry> GetTightBoundingGeometryFromTextPositions(
        ITextPointer* startPosition, ITextPointer* endPosition) = 0;

    // ITextView.cs:192 — position advanced by `count` lines.
    virtual ITextPointer* GetPositionAtNextLine(ITextPointer* position, double suggestedX,
                                                int count, double& newSuggestedX,
                                                int& linesMoved) = 0;

    // ITextView.cs:202 — position advanced by `count` pages.
    virtual ITextPointer* GetPositionAtNextPage(ITextPointer* position, Point suggestedOffset,
                                                int count, Point& newSuggestedOffset,
                                                int& pagesMoved) = 0;

    // ITextView.cs:229 — is `position` at the edge of a caret unit?
    virtual bool IsAtCaretUnitBoundary(ITextPointer* position) = 0;

    // ITextView.cs:275 — next caret-unit-edge position in `direction`.
    virtual ITextPointer* GetNextCaretUnitPosition(ITextPointer* position,
                                                   LogicalDirection direction) = 0;

    // ITextView.cs:300 — caret-unit-edge position after backspacing.
    virtual ITextPointer* GetBackspaceCaretUnitPosition(ITextPointer* position) = 0;

    // ITextView.cs:326 — the TextSegment spanning the line at `position`.
    virtual TextSegment GetLineRange(ITextPointer* position) = 0;

    // ITextView.cs:358 — glyph property runs over [start, end).
    virtual std::vector<std::shared_ptr<GlyphRun>> GetGlyphRuns(ITextPointer* start,
                                                                ITextPointer* end) = 0;

    // ITextView.cs:388 — is `position` contained in this view?
    virtual bool Contains(ITextPointer* position) = 0;

    // [OMITTED-THREADING: ITextView.cs:394/400/411/422 Bring*IntoViewAsync + :429
    //  CancelAsync — dispatcher async path; see the header banner.]

    // ITextView.cs:439 — ensure a clean layout state is available.
    virtual bool Validate() = 0;

    // ITextView.cs:453 — ensure a clean layout at `point`.
    virtual bool Validate(Point point) = 0;

    // ITextView.cs:468 — ensure a clean layout at `position`.
    virtual bool Validate(ITextPointer* position) = 0;

    // ITextView.cs:481 — balance latency after user input (a synchronous hint; no
    // dispatcher mechanism is referenced in the signature).
    virtual void ThrottleBackgroundTasksForUserInput() = 0;

    //------------------------------------------------------
    //  Internal Properties (ITextView.cs:496-521)
    //------------------------------------------------------

    // ITextView.cs:496 — the UIElement owning this view (all coordinates relative to it).
    virtual UIElement* RenderScope() const = 0;

    // ITextView.cs:502 — the container for the displayed text.
    virtual ITextContainer* TextContainer() const = 0;

    // ITextView.cs:511 — is the view in a valid layout state?
    virtual bool IsValid() const = 0;

    // ITextView.cs:516 — does the view render its own selection?
    virtual bool RendersOwnSelection() const = 0;

    // ITextView.cs:521 — the TextSegments representing the view's content.
    virtual std::vector<std::shared_ptr<TextSegment>> TextSegments() const = 0;

    //------------------------------------------------------
    //  Internal Events (ITextView.cs:534-556)
    //------------------------------------------------------

    // [OMITTED-THREADING: ITextView.cs:536/…/550 the four Bring*IntoViewCompleted
    //  events — dispatcher async completion; see the header banner.]

    // ITextView.cs:556 — fired when the TextView is updated and becomes valid.
    std::function<void()> Updated;
};

} // namespace vaml
