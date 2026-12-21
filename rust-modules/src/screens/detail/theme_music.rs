//! Admission for one detail visit. Recheck before starting audio after a lookup.
use crate::player::preview::{Fact, Start};

#[derive(Default)]
pub(super) struct ThemeVisit {
    requested: bool,
    dismissed: bool,
}

impl ThemeVisit {
    pub(super) fn dismiss(&mut self) {
        self.dismissed = true;
    }

    pub(super) fn eligible(&self, enabled: bool, occupied: bool, completed: bool, reason: Option<Start>) -> bool {
        enabled && !self.dismissed && !occupied
            && (completed || matches!(reason, Some(Start::Disabled | Start::Cached(Fact::NoExtra))))
    }

    /// Claim before dispatch so an empty result or a failed request never retries every frame.
    pub(super) fn claim(&mut self, enabled: bool, occupied: bool, completed: bool, reason: Option<Start>) -> bool {
        if self.requested || !self.eligible(enabled, occupied, completed, reason) {
            return false;
        }
        self.requested = true;
        true
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn theme_music_waits_for_trailer_and_teardown() {
        let mut visit = ThemeVisit::default();
        for reason in [None, Some(Start::Accepted), Some(Start::Busy), Some(Start::BreakerOpen),
            Some(Start::BudgetSpent), Some(Start::Cached(Fact::RefusedDirect)), Some(Start::Cached(Fact::Failed))] {
            assert!(!visit.claim(true, false, false, reason));
        }
        assert!(!visit.claim(true, true, true, None));
        assert!(visit.claim(true, false, true, None));
        assert!(!visit.claim(true, false, true, None));
    }

    #[test]
    fn theme_music_is_opt_in_and_dismissal_invalidates_pending_audio() {
        for reason in [Some(Start::Disabled), Some(Start::Cached(Fact::NoExtra))] {
            let mut visit = ThemeVisit::default();
            assert!(!visit.claim(false, false, false, reason));
            assert!(!visit.claim(true, true, false, reason));
            assert!(visit.claim(true, false, false, reason));
            assert!(!visit.claim(true, false, false, reason));
            visit.dismiss();
            assert!(!visit.eligible(true, false, true, reason));
        }
    }
}
