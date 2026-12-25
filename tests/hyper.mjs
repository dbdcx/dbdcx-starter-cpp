// The functions in Hyper: SQL on the hyperdb-wasm of the SDK, which installs the extension like an application does.

export default ({ sql, assertEqual }) => {
    describe('greetings in Hyper', () => {
        it('greets each row and preserves NULL', async () => {
            const { rows } = await sql(`
                SELECT hello(name) FROM (VALUES (1, 'Zoë'), (2, NULL), (3, '')) AS t(i, name) ORDER BY i`);
            assertEqual(rows, [['Hello, Zoë!'], [null], ['Hello!']], 'the greetings');
        });

        it('splits a line and greets each word', async () => {
            const { rows } = await sql("SELECT hello(word) FROM words('Ada Grace') ORDER BY word");
            assertEqual(rows, [['Hello, Ada!'], ['Hello, Grace!']], 'the greetings');
        });
    });
};
