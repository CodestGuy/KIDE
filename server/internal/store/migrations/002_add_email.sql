-- Version 2: required contact email for new registrations.  Existing users
-- remain compatible with NULL email; unverified email is deliberately not a
-- unique identity because ownership has not been proven yet.
ALTER TABLE users ADD COLUMN IF NOT EXISTS email text;
ALTER TABLE users ADD COLUMN IF NOT EXISTS email_normalized text;
ALTER TABLE users ADD COLUMN IF NOT EXISTS email_verified_at timestamptz;
CREATE INDEX IF NOT EXISTS users_email_normalized_idx ON users(email_normalized);
