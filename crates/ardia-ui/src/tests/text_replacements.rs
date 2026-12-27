use ardia_state::omnibox::providers::PluginProvider;
use ardia_state::omnibox::site_search::ScopeKind;
use gpui::TestAppContext;

use super::people::SmartServices;
use super::support::Browser;
use crate::primitives::text_editing::TextServices;

fn browser(cx: &mut TestAppContext) -> Browser {
    let services = std::sync::Arc::new(SmartServices);
    cx.update(|cx| TextServices::install(services, cx));
    let browser = Browser::open_with(cx, |host| {
        host.set_hook_providers(vec![PluginProvider {
            id: format!("{}notes", crate::omnibox::hero::HOOK_PROVIDER_PREFIX),
            title: "Notes".into(),
            keyword: Some("nt".into()),
            global: false,
        }])
    });
    browser.keys(cx, "cmd-l");
    browser
}

fn text(browser: &Browser, cx: &mut TestAppContext) -> String {
    let input = browser.view(cx, |view| view.panel.input.clone());
    input.read_with(cx, |input, _| input.typed().to_owned())
}

fn after_typing(browser: &Browser, cx: &mut TestAppContext, typed: &str) -> String {
    browser.keys(cx, "cmd-a");
    browser.keys(cx, "backspace");
    for key in typed.chars() {
        browser.typed(cx, &key.to_string());
    }
    text(browser, cx)
}

#[gpui::test]
fn the_address_bar_replaces_a_whole_word_on_space_and_keeps_addresses(cx: &mut TestAppContext) {
    let browser = browser(cx);
    for (typed, becomes) in [
        ("omw", "omw"),
        ("omw ", "On my way! "),
        ("go omw home", "go On my way! home"),
        ("(omw) ", "(On my way!) "),
        ("omw.com ", "omw.com "),
        ("omw/a ", "omw/a "),
        ("x ", "y "),
    ] {
        assert_eq!(after_typing(&browser, cx, typed), becomes, "{typed}");
    }
    after_typing(&browser, cx, "omw ");
    browser.keys(cx, "cmd-z");
    assert_eq!(text(&browser, cx), "omw ");
}

#[gpui::test]
fn a_space_typed_inside_the_address_bar_keeps_the_caret_in_place(cx: &mut TestAppContext) {
    let browser = browser(cx);
    after_typing(&browser, cx, "omwhome");
    for _ in 0.."home".len() {
        browser.keys(cx, "left");
    }
    browser.typed(cx, " ");
    browser.typed(cx, "!");
    assert_eq!(text(&browser, cx), "On my way! !home");
}

#[gpui::test]
fn a_site_search_keyword_wins_over_a_replacement_of_the_same_name(cx: &mut TestAppContext) {
    let browser = browser(cx);
    assert_eq!(after_typing(&browser, cx, "my nt "), "my note ");
    let typed = after_typing(&browser, cx, "nt ");
    let scope = browser.view(cx, |view| view.panel.scope.as_ref().map(|s| s.kind));
    assert_eq!((scope, typed.as_str()), (Some(ScopeKind::Provider), ""));
    browser.typed(cx, "omw");
    browser.typed(cx, " ");
    assert_eq!(text(&browser, cx), "On my way! ", "inside the site search");
}
