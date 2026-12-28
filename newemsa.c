int
sym_is_constant(const struct sym *s)
	{
	int ret = 0;
	if (s)
		{
		struct value v = sym_value(s);
		ret = Value_IsConstant(&v);
		}
	return ret;
	}

int
sym_is_allocated(const struct sym *s)
	{
	int ret = 0;
	if (s)
		{
		ret = s->allocated;   /* or whatever the real field/accessor is */
		}
	return ret;
	}

static struct mstring *
emit_mstring_stmt_assign(struct stmt *s, struct scope *scope, struct mstring *locals)
	{
	struct mstring *ret = mstring_new("", "emsa");
	struct mstring *emit_id = emit_id_for_var(stmt_name(s), scope);
	struct sym *sym = sym_find(stmt_name(s), scope);
	struct mstring *decls = NULL;
	struct mstring *rhs = NULL;
	if (sym && sym_is_allocated(sym) && sym_is_constant(sym))
		{
		diagnose(DIAG_ERROR, DBG_EMIT, "emsa", s->line, 0,
		         "cannot assign to constant '%s'", stmt_name(s));
		mstring_append("/* rejected assignment to constant */\n", ret);
		}
	else
		{
		if (!sym || !sym_is_allocated(sym))
			{
			decls = (scope_outer(scope) == NULL) ? global_declares : locals;
			mstring_append(stmt_is_const(s) ? "const struct value " : "struct value ", decls);
			mstring_append(mstring_cstr(emit_id), decls);
			mstring_append(" = Value_Empty();\n", decls);
			if (!sym)
				{
				sym = scope_insert(stmt_name(s), scope);
				}
			if (sym)
				{
				sym_mark_allocated(sym, 1);
				if (stmt_is_const(s))
					{
					sym_set_constant(sym);
					}
				}
			}
		mstring_append(mstring_cstr(emit_id), ret);
		mstring_append(" = ", ret);
		rhs = emit_expr(s->expr, scope);
		if (rhs)
			{
			mstring_append(mstring_cstr(rhs), ret);
			}
		else
			{
			diagnose(DIAG_ERROR, DBG_EMIT, "emsa", s->line, 0, "%s no rhs", stmt_name(s));
			mstring_append("Value_Empty()", ret);
			}
		mstring_append(";\n", ret);
		}
	mstring_free(rhs, "emsa");
	mstring_free(emit_id, "emsa");
	return ret;
	}

void
sym_set_constant(struct sym *s)
	{
	if (s)
		{
		struct value v = sym_value(s);
		Value_Set_Constant(&v);
		sym_set_value(v, s);
		}
	}