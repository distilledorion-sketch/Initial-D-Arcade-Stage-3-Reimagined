-- Release 1.00 (build .73) keeps Season 2 / epoch 3 and every existing score.
-- Apply after publishing 1.00 and deploying its matching Worker configuration.
-- Reapplication cannot downgrade a later required build or reset a season.
UPDATE settings SET value='0.3.95-community-replays.73'
WHERE key='leaderboard_required_build' AND value='0.3.95-community-replays.56';
