#pragma once
#include <oleacc.h>

// The IAccessible2 and IAccessible2_2 COM ABI through get_attribute, from
// LinuxA11y/IAccessible2 (api/Accessible2*.idl). See IAccessible2-LICENSE.txt.
namespace ia2 {
struct Relation;
struct Locale;
struct Accessible : IAccessible {
    virtual HRESULT STDMETHODCALLTYPE get_nRelations(long*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_relation(long, Relation**) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_relations(long, Relation**, long*) = 0;
    virtual HRESULT STDMETHODCALLTYPE role(long*) = 0;
    virtual HRESULT STDMETHODCALLTYPE scrollTo(int) = 0;
    virtual HRESULT STDMETHODCALLTYPE scrollToPoint(int, long, long) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_groupPosition(long*, long*, long*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_states(long*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_extendedRole(BSTR*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_localizedExtendedRole(BSTR*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_nExtendedStates(long*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_extendedStates(long, BSTR**, long*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_localizedExtendedStates(long, BSTR**, long*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_uniqueID(long*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_windowHandle(HWND*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_indexInParent(long*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_locale(Locale*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_attributes(BSTR*) = 0;
};
struct Accessible2 : Accessible {
    virtual HRESULT STDMETHODCALLTYPE get_attribute(BSTR, VARIANT*) = 0;
};
constexpr IID accessibleId{0xe89f726e, 0xc4f4, 0x4c19, {0xbb, 0x19, 0xb6, 0x47, 0xd7, 0xfa, 0x84, 0x78}};
constexpr IID accessible2Id{0x6c9430e9, 0x299d, 0x4e6f, {0xbd, 0x01, 0xa8, 0x2a, 0x1e, 0x88, 0xd3, 0xff}};
} // namespace ia2
