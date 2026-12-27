use ardia_state::omnibox::site_search::KeywordBySpace;
use gpui::App;

use super::CommandPanel;
use crate::primitives::text_input::Edit;

impl CommandPanel {
    pub(super) fn space_just_typed(
        &self,
        keyword: Option<&KeywordBySpace>,
        before: &str,
        next: &str,
        edit: Edit,
        cx: &App,
    ) -> Option<usize> {
        if let Some(keyword) = keyword {
            return keyword.from.len().checked_sub(1);
        }
        let space = self.input.read(cx).selection().start.checked_sub(1)?;
        let one_more = !edit.deleting && edit.inserted == 1 && next.len() == before.len() + 1;
        (one_more && next.as_bytes().get(space) == Some(&b' ')).then_some(space)
    }

    pub(super) fn replace_word_at(&mut self, space: Option<usize>, cx: &mut App) {
        if let Some(space) = space {
            self.typed = self.input.update(cx, |input, cx| {
                input.replace_word_before(space, cx);
                input.typed().to_owned()
            });
        }
    }
}
